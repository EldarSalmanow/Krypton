#include <krypton/client/ui/session_worker.h>

#include <krypton/client/services/session_service.h>


namespace krypton::client::ui {

    SessionWorker::SessionWorker(
        std::unique_ptr<services::SessionService> session
    ) : session_(session.release()) {
        qRegisterMetaType<std::string>();
        qRegisterMetaType<network::ContactList>();
        qRegisterMetaType<std::vector<ChatSummary>>();
        qRegisterMetaType<std::vector<TransferSummary>>();
        qRegisterMetaType<repositories::MessagePage>();
        qRegisterMetaType<repositories::MessageRecord>();
        qRegisterMetaType<TransferId>();

        session_->moveToThread(&thread_);
        connect(&thread_, &QThread::finished, session_, &QObject::deleteLater);
        connect(session_, &services::SessionService::ErrorOccurred, this, [this] (const std::string &message) {
            Q_EMIT ErrorOccurred(QString::fromStdString(message));
        });

        thread_.start();
    }

    SessionWorker::~SessionWorker() {
        thread_.quit();
        thread_.wait();
    }

    auto SessionWorker::Session() const -> services::SessionService * {
        return session_;
    }

    auto SessionWorker::Busy() const -> bool {
        return busy_;
    }

    auto SessionWorker::Execute(
        std::function<void(services::SessionService &)> command
    ) -> void {
        if (busy_) {
            return;
        }

        busy_ = true;

        Q_EMIT BusyChanged();

        QMetaObject::invokeMethod(session_, [this, command = std::move(command)] {
            auto result = TryInvoke([&] {
                command(*session_);
            });

            QMetaObject::invokeMethod(this, [this, result = std::move(result)] {
                if (!result) {
                    Q_EMIT ErrorOccurred(QString::fromStdString(result.error().message));
                }

                busy_ = false;

                Q_EMIT BusyChanged();
            });
        });
    }

} // namespace krypton::client::ui
