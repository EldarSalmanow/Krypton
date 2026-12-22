#ifndef KRYPTON_CLIENT_CONTACT_SERVICE_H
#define KRYPTON_CLIENT_CONTACT_SERVICE_H

#include <krypton/client/network/grpc_client.h>


namespace krypton::client::services {

    class ContactService : public QObject {
        Q_OBJECT

    public:
        explicit ContactService(
            network::GrpcClient &grpc
        );

    public:
        auto ListContacts() -> void;

        auto DeleteContact(
            const std::string &user_id
        ) -> void;

        auto CreateInvite(
            const std::string &login
        ) -> void;

        auto RespondToInvite(
            const std::string &invite_id,
            bool accept
        ) -> void;

    Q_SIGNALS:
        void ContactsChanged(
            network::ContactList contacts
        );

        void ContactDeleted();

        void InviteSent(
            std::string login
        );

        void ErrorOccurred(
            Error error
        );

    private:
        network::GrpcClient &grpc_;
    };

} // namespace krypton::client::services

#endif //KRYPTON_CLIENT_CONTACT_SERVICE_H
