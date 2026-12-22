#include <krypton/client/ui/main_view_model.h>

#include <krypton/client/services/session_service.h>


namespace krypton::client::ui {

    MainViewModel::MainViewModel(
        std::unique_ptr<services::SessionService> session,
        QString default_address
    ) : worker_(std::move(session)),
        auth_(worker_, std::move(default_address)),
        contacts_(worker_),
        chat_(worker_),
        transfers_(worker_) {
        connect(worker_.Session(), &services::SessionService::OnlineChanged, this, [this] (bool online) {
            online_ = online;
            Q_EMIT availabilityChanged();
        });

        connect(&worker_, &SessionWorker::BusyChanged, this, [this] {
            if (Busy()) {
                clearError();
            }

            Q_EMIT availabilityChanged();
        });

        connect(&worker_, &SessionWorker::ErrorOccurred, this, [this] (const QString &message) {
            error_ = message;
            Q_EMIT errorChanged();
        });
    }

    auto MainViewModel::Auth() -> AuthViewModel * {
        return &auth_;
    }

    auto MainViewModel::Contacts() -> ContactsViewModel * {
        return &contacts_;
    }

    auto MainViewModel::Chat() -> ChatViewModel * {
        return &chat_;
    }

    auto MainViewModel::Transfers() -> TransferViewModel * {
        return &transfers_;
    }

    auto MainViewModel::Online() const -> bool {
        return online_;
    }

    auto MainViewModel::Available() const -> bool {
        return online_ && !Busy();
    }

    auto MainViewModel::Busy() const -> bool {
        return worker_.Busy();
    }

    auto MainViewModel::Error() const -> QString {
        return error_;
    }

    void MainViewModel::clearError() {
        if (!error_.isEmpty()) {
            error_.clear();

            Q_EMIT errorChanged();
        }
    }

} // namespace krypton::client::ui
