#include <krypton/client/transfers/transfer_manager.h>

#include <krypton/client/network/grpc_gateway.h>
#include <krypton/client/transfers/media.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <QUuid>

#include <algorithm>
#include <stdexcept>

namespace krypton::client {
    namespace wire = api::v1;
    using Clock = std::chrono::steady_clock;

    TransferManager::TransferManager(std::function<std::optional<Cipher>(const QString &)> resolve)
        : resolve_(std::move(resolve)) {
        workers_.setMaxThreadCount(2);
    }

    TransferManager::~TransferManager() {
        Reset();
        workers_.waitForDone();
    }

    auto TransferManager::JobFor(bool outgoing) -> std::shared_ptr<Job> & {
        return outgoing ? upload_ : download_;
    }

    auto TransferManager::Report(bool outgoing, const QString &stage, double value) -> void {
        auto &progress = outgoing ? upload_progress_ : download_progress_;
        progress = stage.isEmpty() ? QVariantMap{} : QVariantMap{{"stage", stage}, {"value", value}};
        emit ProgressChanged();
    }

    auto TransferManager::Start(QString chat, QString id, bool outgoing, const QString &stage, Task task) -> void {
        auto job = std::make_shared<Job>(Job{std::move(chat), std::move(id), outgoing, {}});
        JobFor(outgoing) = job;
        Report(outgoing, stage);
        workers_.start([this, job, task = std::move(task)] {
            const auto progress = [this, job](const QString &stage, double value) {
                QMetaObject::invokeMethod(this, [this, job, stage, value] {
                    if (job == JobFor(job->outgoing) && !job->stop.stop_requested()) {
                        Report(job->outgoing, stage, value);
                    }
                }, Qt::QueuedConnection);
            };
            Message message;
            QString error;
            try {
                if (!job->stop.stop_requested()) {
                    message = task(job->stop.get_token(), progress);
                }
            } catch (const std::exception &failure) {
                error = QString::fromUtf8(failure.what());
            }
            QMetaObject::invokeMethod(this, [this, job, message = std::move(message), error] {
                auto &current = JobFor(job->outgoing);
                if (job != current) {
                    return;
                }
                current.reset();
                Report(job->outgoing);
                if (!job->stop.stop_requested()) {
                    if (error.isEmpty()) {
                        emit Completed(job->chat, job->id, job->outgoing, message);
                    } else {
                        emit Failed(error);
                    }
                }
                Resume();
            }, Qt::QueuedConnection);
        });
    }

    auto TransferManager::Send(std::shared_ptr<GrpcGateway> server, QString chat, Cipher cipher,
                               Message message, QUrl file) -> void {
        if (upload_) {
            return;
        }
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        Start(chat, id, true, QStringLiteral("Шифрование"),
            [server = std::move(server), chat, id, cipher, message = std::move(message), file](auto stop, const auto &report) {
                auto content = file.isEmpty() ? message : ReadAttachment(file, stop);
                const auto name = content.name.toUtf8();
                auto payload = core::EncodePayload({{name.constData(), static_cast<std::size_t>(name.size())},
                    {reinterpret_cast<const std::uint8_t *>(content.data.constData()), static_cast<std::size_t>(content.data.size())}});
                if (payload.size() >= api::MAX_CIPHER_PACKET_BYTES) {
                    throw std::runtime_error("Message is too large");
                }
                auto iv = core::CipherFactory::RandomIv(cipher.settings);
                auto context = core::CipherFactory::Create(cipher.settings, *cipher.key, iv);
                auto bytes = context.Encrypt(std::move(payload), [&](double value) { report(QStringLiteral("Шифрование"), value); }, stop);
                report(QStringLiteral("Отправка"), 0);
                if (!server->Upload(stop, chat.toStdString(), id.toStdString(), {std::move(iv), std::move(bytes)},
                    [&](double value) { report(QStringLiteral("Отправка"), value); })) {
                    throw std::runtime_error("Transfer interrupted");
                }
                return content;
            });
    }

    auto TransferManager::Receive(const wire::CipherFragment &fragment) -> void {
        const auto id = QString::fromStdString(fragment.transfer_id());
        const auto chat = QString::fromStdString(fragment.chat_id());
        auto entry = incoming_.find(id);
        if (entry == incoming_.end()) {
            if (!api::IsFirstCipherFragment(fragment)) {
                return;
            }
            api::CipherDownload transfer(fragment);
            if (incoming_.size() == 4) {
                incoming_.erase(std::ranges::min_element(incoming_, {}, [](const auto &item) {
                    return item.second.updated;
                }));
            }
            entry = incoming_.emplace(id, Incoming{chat, std::move(transfer), Clock::now()}).first;
        }
        auto &incoming = entry->second;
        if (incoming.chat != chat) {
            return;
        }
        const auto valid = incoming.transfer.Push(fragment);
        if (!valid || fragment.state() == wire::TRANSFER_ABORTED) {
            incoming_.erase(entry);
            if (incoming_.empty() && !download_) {
                Report(false);
            }
            if (!valid && fragment.state() != wire::TRANSFER_ABORTED) {
                emit Failed(QStringLiteral("Некорректный фрагмент сообщения"));
            }
        } else if (fragment.state() == wire::TRANSFER_COMPLETED) {
            incoming.updated = Clock::now();
            Resume();
        } else {
            incoming.updated = Clock::now();
            if (!download_) {
                Report(false, QStringLiteral("Получение"), incoming.transfer.Sequence().Progress());
            }
        }
    }

    auto TransferManager::Resume() -> void {
        if (download_) {
            return;
        }
        for (auto entry = incoming_.begin(); entry != incoming_.end(); ++entry) {
            auto &[chat, transfer, updated] = entry->second;
            if (transfer.Sequence().State() != wire::TRANSFER_COMPLETED) {
                continue;
            }
            const auto cipher = resolve_(chat);
            if (!cipher) {
                continue;
            }
            auto packet = std::move(transfer).Packet();
            const auto id = entry->first;
            const auto room = chat;
            incoming_.erase(entry);
            Start(room, id, false, QStringLiteral("Расшифрование"),
                [packet = std::move(packet), cipher = *cipher](auto stop, const auto &report) mutable {
                    auto context = core::CipherFactory::Create(cipher.settings, *cipher.key, packet.iv);
                    const auto data = context.Decrypt(std::move(packet.ciphertext),
                        [&](double value) { report(QStringLiteral("Расшифрование"), value); }, stop);
                    return ReadMessage(core::DecodePayload(data));
                });
            return;
        }
    }

    auto TransferManager::CancelUpload() -> void {
        if (upload_) {
            upload_->stop.request_stop();
        }
    }

    auto TransferManager::CancelDownload() -> void {
        if (download_) {
            download_->stop.request_stop();
        }
        incoming_.clear();
        Report(false);
    }

    auto TransferManager::Drop(const QString &chat) -> void {
        if (upload_ && upload_->chat == chat) {
            CancelUpload();
        }
        if (download_ && download_->chat == chat) {
            download_->stop.request_stop();
        }
        std::erase_if(incoming_, [&](const auto &entry) { return entry.second.chat == chat; });
        if (incoming_.empty() && !download_) {
            Report(false);
        }
    }

    auto TransferManager::Reset() -> void {
        CancelUpload();
        CancelDownload();
        upload_.reset();
        download_.reset();
        Report(true);
    }
}
