#include <krypton/client/transfers.h>

#include <krypton/api/protocol.h>
#include <krypton/client/gateway.h>

#include <QUuid>

#include <algorithm>
#include <stdexcept>

namespace krypton::client {

    Transfers::Transfers(Resolve resolve) : resolve_(std::move(resolve)) {
        workers_.setMaxThreadCount(2);
    }

    Transfers::~Transfers() {
        Clear();
        workers_.waitForDone();
    }

    auto Transfers::Upload() const -> QVariantMap {
        return upload_progress_;
    }

    auto Transfers::Download() const -> QVariantMap {
        return download_progress_;
    }

    auto Transfers::Active(bool outgoing) -> std::shared_ptr<Job> & {
        return outgoing ? upload_ : download_;
    }

    auto Transfers::Progress(bool outgoing, const QString &stage, double value) -> void {
        auto &progress = outgoing ? upload_progress_ : download_progress_;
        progress = stage.isEmpty() ? QVariantMap{} : QVariantMap{{"stage", stage}, {"value", value}};
        emit ProgressChanged();
    }

    auto Transfers::Start(Id id, bool outgoing, QString stage, Task task) -> void {
        auto job = std::make_shared<Job>(Job{std::move(id), outgoing, {}});
        Active(outgoing) = job;
        Progress(outgoing, stage);

        workers_.start([this, job, task = std::move(task)] {
            const auto report = [this, job](const QString &step, double value) {
                QMetaObject::invokeMethod(this, [this, job, step, value] {
                    if (Active(job->outgoing) == job && !job->stop.stop_requested()) {
                        Progress(job->outgoing, step, value);
                    }
                }, Qt::QueuedConnection);
            };
            std::optional<Codec::Message> message;
            QString error;
            try {
                if (!job->stop.stop_requested()) {
                    message = task(job->stop.get_token(), report);
                }
            } catch (const std::exception &failure) {
                error = QString::fromUtf8(failure.what());
            }
            QMetaObject::invokeMethod(this, [this, job, message = std::move(message), error]() mutable {
                auto &active = Active(job->outgoing);
                if (active != job) {
                    return;
                }
                active.reset();
                Progress(job->outgoing);
                if (message && (job->outgoing || !job->stop.stop_requested())) {
                    emit Completed(QString::fromStdString(job->id.first), QString::fromStdString(job->id.second),
                                   job->outgoing, std::move(*message));
                } else if (!error.isEmpty() && !job->stop.stop_requested()) {
                    emit Failed(error);
                }
                Resume();
            }, Qt::QueuedConnection);
        });
    }

    auto Transfers::Send(std::shared_ptr<Gateway> gateway, std::string chat, Cipher cipher,
                         Codec::Message message, QUrl file) -> void {
        if (upload_) {
            return;
        }
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        const auto encrypting = QStringLiteral("Шифрование");
        Start({chat, id}, true, encrypting,
              [gateway = std::move(gateway), chat, id, cipher = std::move(cipher),
               message = std::move(message), file = std::move(file), encrypting](auto stop, const auto &report) mutable {
            if (!file.isEmpty()) {
                message = Codec::Read(file, stop);
            }
            const auto packet = Codec::Encrypt(message, cipher.settings, *cipher.key,
                                               [&](double value) { report(encrypting, value); }, stop);
            const auto sending = QStringLiteral("Отправка");
            report(sending, 0);
            gateway->Upload(chat, id, packet, [&](double value) { report(sending, value); }, stop);
            return std::move(message);
        });
    }

    auto Transfers::Receive(const wire::CipherFragment &fragment) -> void {
        const Id id{fragment.chat_id(), fragment.transfer_id()};
        if (fragment.state() == wire::TRANSFER_ABORTED) {
            if (incoming_.erase(id) != 0 && incoming_.empty() && !download_) {
                Progress(false);
            }
            return;
        }
        auto entry = incoming_.find(id);
        if (entry == incoming_.end()) {
            if (!api::IsFirstCipherFragment(fragment)) {
                return;
            }
            const auto cipher = resolve_(id.first);
            if (!cipher) {
                return;
            }
            api::FragmentAssembler assembler(fragment, api::ExpectedIvSize(cipher->settings));
            if (incoming_.size() == 4) {
                incoming_.erase(std::ranges::min_element(incoming_, {}, [](const auto &item) {
                    return item.second.order;
                }));
            }
            entry = incoming_.emplace(id, Incoming{std::move(assembler), ++order_}).first;
        }
        auto &assembler = entry->second.assembler;
        if (!assembler.Push(fragment)) {
            incoming_.erase(entry);
            if (incoming_.empty() && !download_) {
                Progress(false);
            }
            throw std::invalid_argument("Неверный фрагмент сообщения");
        }
        entry->second.order = ++order_;
        if (!download_) {
            Progress(false, QStringLiteral("Получение"), assembler.Progress());
        }
        Resume();
    }

    auto Transfers::Resume() -> void {
        if (download_) {
            return;
        }
        auto next = incoming_.end();
        std::optional<Cipher> cipher;
        for (auto it = incoming_.begin(); it != incoming_.end(); ++it) {
            if (it->second.assembler.State() == wire::TRANSFER_COMPLETED &&
                (next == incoming_.end() || it->second.order < next->second.order)) {
                const auto candidate = resolve_(it->first.first);
                if (candidate && candidate->key) {
                    next = it;
                    cipher = candidate;
                }
            }
        }
        if (next == incoming_.end()) {
            return;
        }
        const auto id = next->first;
        auto packet = std::move(next->second.assembler).TakePacket();
        incoming_.erase(next);
        const auto decrypting = QStringLiteral("Расшифрование");
        Start(id, false, decrypting,
              [packet = std::move(packet), cipher = std::move(*cipher), decrypting](auto stop, const auto &report) mutable {
            return Codec::Decrypt(std::move(packet), cipher.settings, *cipher.key,
                                  [&](double value) { report(decrypting, value); }, stop);
        });
    }

    auto Transfers::CancelUpload() -> void {
        if (upload_) {
            upload_->stop.request_stop();
        }
    }

    auto Transfers::CancelDownload() -> void {
        incoming_.clear();
        Stop(download_);
        Progress(false);
    }

    auto Transfers::Stop(std::shared_ptr<Job> &job) -> void {
        if (job) {
            job->stop.request_stop();
            job.reset();
        }
    }

    auto Transfers::Forget(const std::string &chat) -> void {
        if (upload_ && upload_->id.first == chat) {
            Stop(upload_);
            Progress(true);
        }
        if (download_ && download_->id.first == chat) {
            Stop(download_);
            Progress(false);
        }
        std::erase_if(incoming_, [&](const auto &entry) { return entry.first.first == chat; });
        if (incoming_.empty() && !download_) {
            Progress(false);
        }
        Resume();
    }

    auto Transfers::Clear() -> void {
        Stop(upload_);
        CancelDownload();
        Progress(true);
    }

}
