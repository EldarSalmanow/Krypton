#ifndef KRYPTON_CLIENT_AUTH_VIEW_MODEL_H
#define KRYPTON_CLIENT_AUTH_VIEW_MODEL_H

#include <QObject>
#include <QtQml/qqmlregistration.h>


namespace krypton::client::ui {

    class SessionWorker;

    class AuthViewModel : public QObject {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(QString defaultAddress READ DefaultAddress CONSTANT)
        Q_PROPERTY(QString currentLogin READ CurrentLogin NOTIFY accountChanged)

    public:
        AuthViewModel(
            SessionWorker &worker,
            QString default_address
        );

    public:
        auto DefaultAddress() const -> QString;

        auto CurrentLogin() const -> QString;

        Q_INVOKABLE void login(
            QString address,
            QString login,
            QString password
        );

        Q_INVOKABLE void registerUser(
            QString address,
            QString login,
            QString password
        );

        Q_INVOKABLE void logout();

        Q_INVOKABLE void reconnect();

    Q_SIGNALS:
        void accountChanged();

    private:
        SessionWorker &worker_;
        QString default_address_;
        QString login_;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_AUTH_VIEW_MODEL_H
