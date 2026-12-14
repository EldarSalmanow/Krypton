#include <krypton/client/transfers.h>

#include <krypton/api/cipher.h>
#include <krypton/client/files.h>
#include <krypton/client/gateway.h>

#include <QUuid>

#include <algorithm>


namespace krypton::client {

    using namespace std::chrono_literals;

    Transfers::Transfers(QObject *parent) : QObject(parent), workers_(this), timer_(this) {
        workers_.setMaxThreadCount(2);
        connect(&timer_, &QTimer::timeout, this, &Transfers::Expire);
    }

    Transfers::~Transfers() {
        Clear();
    }

    auto Transfers::Job::Tag() const -> QString {
        return (outgoing ? "out/" : "in/") + chat + "/" + id;
    }

    auto Transfers::Update(const JobPtr &job, const QString &stage, double value) -> void {
        if (stage.isEmpty()) {
            progress_.remove(job->Tag());
        } else {
            progress_[job->Tag()] = QVariantMap{
                {"tag", job->Tag()}, {"peer", job->peer}, {"outgoing", job->outgoing},
                {"stage", stage}, {"value", value}
            };
        }

        Q_EMIT ProgressChanged(progress_.values());
    }

    auto Transfers::Report(const JobPtr &job, const QString &stage) -> Crypto::Progress {
        return [this, job, stage] (double value) {
            QMetaObject::invokeMethod(this, [this, job, stage, value] {
                if (!job->stop.stop_requested()) {
                    Update(job, stage, value);
                }
            }, Qt::QueuedConnection);
        };
    }

    auto Transfers::Send(
        Gateway &gateway,
        const Chat &chat,
        Message message,
        const QUrl &file
    ) -> void {
        if (upload_) {
            throw std::runtime_error("Дождитесь завершения отправки");
        }

        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        upload_ = std::make_shared<Job>(Job{QString::fromStdString(chat.info.id()), id,
                                           QString::fromStdString(chat.info.peer_login()), true});
        Update(upload_, file.isEmpty() ? "Шифрование" : "Чтение файла", 0);

        workers_.start([this, &gateway, job = upload_, settings = chat.info.cipher(), key = chat.Key(),
                        message = std::move(message), file]() mutable {
            const auto stop = job->stop.get_token();
            try {
                if (!file.isEmpty()) {
                    message = ReadFileMessage(file, stop);
                }

                const auto data = Crypto::Encrypt(message, settings, *key, Report(job, "Шифрование"), stop);
                gateway.Upload(job->chat.toStdString(), job->id.toStdString(), data, Report(job, "Отправка"), stop);

                message.preview = MakePreview(message);
                Finish(job, std::move(message), {});
            } catch (const std::exception &error) {
                Finish(job, {}, QString::fromUtf8(error.what()));
            }
        });
    }

    auto Transfers::Receive(const Chat &chat, const wire::Fragment &fragment) -> void {
        const auto chat_id = QString::fromStdString(fragment.chat_id());
        const auto id = QString::fromStdString(fragment.transfer_id());
        auto entry = std::ranges::find_if(incoming_, [&] (const Incoming &item) {
            return item.job->chat == chat_id && item.job->id == id;
        });

        if (fragment.type() == wire::ABORT) {
            if (entry != incoming_.end()) {
                Cancel(entry->job->Tag());
            }
            return;
        }

        if (entry == incoming_.end()) {
            // Остаток отменённой передачи пропускаем, общий поток продолжает работать.
            if (fragment.index() != 0) {
                return;
            }
            if (incoming_.size() >= 4) {
                throw std::runtime_error("Слишком много незавершённых передач");
            }

            auto job = std::make_shared<Job>(Job{chat_id, id, QString::fromStdString(chat.info.peer_login()), false});
            const auto &settings = chat.info.cipher();
            incoming_.push_back({job, settings, chat.Key(), api::TransferReader(api::IvSize(settings))});
            entry = std::prev(incoming_.end());
            if (!timer_.isActive()) {
                timer_.start(5s);
            }
        }

        try {
            entry->reader.Read(fragment, entry->data);
        } catch (...) {
            Cancel(entry->job->Tag());
            throw;
        }

        entry->updated = std::chrono::steady_clock::now();
        Update(entry->job, "Получение", entry->reader.Progress());

        if (entry->reader.IsComplete()) {
            Update(entry->job, entry->key ? "В очереди" : "Ожидание ключа", 1);
            StartNext();
        }
    }

    auto Transfers::ProvideKey(const Chat &chat) -> void {
        for (auto &item : incoming_) {
            if (item.reader.ChatId() == chat.info.id()) {
                item.key = chat.Key();
            }
        }
        StartNext();
    }

    auto Transfers::StartNext() -> void {
        if (download_) {
            return;
        }

        const auto entry = std::ranges::find_if(incoming_, [] (const Incoming &item) {
            return item.reader.IsComplete() && item.key;
        });
        if (entry == incoming_.end()) {
            return;
        }

        auto item = std::move(*entry);
        incoming_.erase(entry);
        download_ = item.job;
        Update(download_, "Расшифрование", 0);

        workers_.start([this, item = std::move(item)]() mutable {
            try {
                auto message = Crypto::Decrypt(std::move(item.data), item.settings, *item.key,
                                               Report(item.job, "Расшифрование"), item.job->stop.get_token());
                message.preview = MakePreview(message);
                Finish(item.job, std::move(message), {});
            } catch (const std::exception &error) {
                Finish(item.job, {}, QString::fromUtf8(error.what()));
            }
        });
    }

    auto Transfers::Finish(const JobPtr &job, Message message, QString error) -> void {
        QMetaObject::invokeMethod(this, [this, job, message = std::move(message), error]() mutable {
            auto &active = job->outgoing ? upload_ : download_;
            if (active != job) {
                return;
            }

            active.reset();
            Update(job, {}, 0);
            if (error.isEmpty() && (job->outgoing || !job->stop.stop_requested())) {
                Q_EMIT Completed(job->chat, job->id, job->outgoing, std::move(message));
            } else if (!job->stop.stop_requested()) {
                Q_EMIT Failed(error);
            }
            StartNext();
        }, Qt::QueuedConnection);
    }

    auto Transfers::Cancel(const QString &tag) -> void {
        for (const auto &job : {upload_, download_}) {
            if (job && job->Tag() == tag) {
                job->stop.request_stop();
                return;
            }
        }

        incoming_.remove_if([&] (const Incoming &item) { return item.job->Tag() == tag; });
        progress_.remove(tag);
        Q_EMIT ProgressChanged(progress_.values());
    }

    auto Transfers::Expire() -> void {
        const auto now = std::chrono::steady_clock::now();
        const auto expired = incoming_.remove_if([&] (const Incoming &item) {
            if (now - item.updated < 1min || (item.reader.IsComplete() && item.key)) {
                return false;
            }
            progress_.remove(item.job->Tag());
            return true;
        });
        if (expired) {
            Q_EMIT ProgressChanged(progress_.values());
            Q_EMIT Failed("Истекло время ожидания передачи");
        }
        if (incoming_.empty()) {
            timer_.stop();
        }
    }

    auto Transfers::Forget(const std::string &chat) -> void {
        for (const auto &job : {upload_, download_}) {
            if (job && job->chat == QString::fromStdString(chat)) {
                job->stop.request_stop();
            }
        }

        incoming_.remove_if([&] (const Incoming &item) {
            if (item.reader.ChatId() != chat) {
                return false;
            }
            progress_.remove(item.job->Tag());
            return true;
        });
        Q_EMIT ProgressChanged(progress_.values());
    }

    auto Transfers::Clear() -> void {
        timer_.stop();
        for (const auto &job : {upload_, download_}) {
            if (job) {
                job->stop.request_stop();
            }
        }
        workers_.waitForDone();
        upload_.reset();
        download_.reset();
        incoming_.clear();
        progress_.clear();
        Q_EMIT ProgressChanged({});
    }

} // namespace krypton::client
