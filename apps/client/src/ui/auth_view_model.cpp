#include <krypton/client/ui/auth_view_model.h>

#include <krypton/client/services/session_service.h>
#include <krypton/client/ui/session_worker.h>


namespace krypton::client::ui {

    AuthViewModel::AuthViewModel(
        SessionWorker &worker,
        QString default_address
    ) : worker_(worker),
        default_address_(std::move(default_address)) {
        connect(worker.Session(), &services::SessionService::AccountChanged, this, [this] (const std::string &login) {
            login_ = QString::fromStdString(login);

            Q_EMIT accountChanged();
        });
    }

    auto AuthViewModel::DefaultAddress() const -> QString {
        return default_address_;
    }

    auto AuthViewModel::CurrentLogin() const -> QString {
        return login_;
    }

    void AuthViewModel::login(
        QString address,
        QString login,
        QString password
    ) {
        worker_.Execute([address, login, password] (services::SessionService &session) {
            session.Login(address.trimmed().toStdString(), login.trimmed().toStdString(), password.toStdString());
        });
    }

    void AuthViewModel::registerUser(
        QString address,
        QString login,
        QString password
    ) {
        worker_.Execute([address, login, password] (services::SessionService &session) {
            session.Register(address.trimmed().toStdString(), login.trimmed().toStdString(), password.toStdString());
        });
    }

    void AuthViewModel::logout() {
        worker_.Execute(&services::SessionService::Logout);
    }

    void AuthViewModel::reconnect() {
        worker_.Execute(&services::SessionService::Reconnect);
    }

} // namespace krypton::client::ui
