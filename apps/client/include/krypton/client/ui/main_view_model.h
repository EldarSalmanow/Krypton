#ifndef KRYPTON_CLIENT_MAIN_VIEW_MODEL_H
#define KRYPTON_CLIENT_MAIN_VIEW_MODEL_H

#include <krypton/client/ui/auth_view_model.h>
#include <krypton/client/ui/chat_view_model.h>
#include <krypton/client/ui/contacts_view_model.h>
#include <krypton/client/ui/session_worker.h>
#include <krypton/client/ui/transfer_view_model.h>


namespace krypton::client::ui {

    class MainViewModel : public QObject {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(AuthViewModel *auth READ Auth CONSTANT)
        Q_PROPERTY(ContactsViewModel *contacts READ Contacts CONSTANT)
        Q_PROPERTY(ChatViewModel *chat READ Chat CONSTANT)
        Q_PROPERTY(TransferViewModel *transfers READ Transfers CONSTANT)

        Q_PROPERTY(bool online READ Online NOTIFY availabilityChanged)
        Q_PROPERTY(bool busy READ Busy NOTIFY availabilityChanged)
        Q_PROPERTY(bool available READ Available NOTIFY availabilityChanged)
        Q_PROPERTY(QString error READ Error NOTIFY errorChanged)

    public:
        MainViewModel(
            std::unique_ptr<services::SessionService> session,
            QString default_address
        );

    public:
        auto Auth() -> AuthViewModel *;

        auto Contacts() -> ContactsViewModel *;

        auto Chat() -> ChatViewModel *;

        auto Transfers() -> TransferViewModel *;

        auto Online() const -> bool;

        auto Available() const -> bool;

        auto Busy() const -> bool;

        auto Error() const -> QString;

        Q_INVOKABLE void clearError();

    Q_SIGNALS:
        void availabilityChanged();

        void errorChanged();

    private:
        SessionWorker worker_;
        AuthViewModel auth_;
        ContactsViewModel contacts_;
        ChatViewModel chat_;
        TransferViewModel transfers_;
        bool online_ = false;
        QString error_;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_MAIN_VIEW_MODEL_H
