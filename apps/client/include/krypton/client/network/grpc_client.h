#ifndef KRYPTON_CLIENT_GRPC_CLIENT_H
#define KRYPTON_CLIENT_GRPC_CLIENT_H

#include <krypton/api/transfer.h>

#include <krypton/client/app/config.h>
#include <krypton/client/utils/result.h>

#include <chat.pb.h>
#include <contact.pb.h>
#include <notification.pb.h>
#include <transfer.pb.h>

#include <QObject>

#include <functional>
#include <memory>
#include <stop_token>
#include <vector>


namespace krypton::client::network {

    struct ContactList {
        std::vector<api::v1::Contact> contacts;
        std::vector<api::v1::ContactInvite> invites;
    };

    class GrpcClient : public QObject {
        Q_OBJECT

    public:
        GrpcClient(
            const std::string &address,
            NetworkConfig config
        );

    public:
        ~GrpcClient() override;

    public:
        /*
         * AuthService
         */

        auto Register(
            const std::string &login,
            const std::string &password
        ) -> Result<api::v1::Contact>;

        auto Login(
            const std::string &login,
            const std::string &password
        ) -> Result<api::v1::Contact>;

        auto Logout() -> Result<>;

        /*
         * ContactService
         */

        auto ListContacts() -> Result<ContactList>;

        auto DeleteContact(
            const std::string &user_id
        ) -> Result<>;

        auto CreateInvite(
            const std::string &login
        ) -> Result<>;

        auto RespondToInvite(
            const std::string &invite_id,
            bool accept
        ) -> Result<>;

        /*
         * ChatService
         */

        auto CreateChat(
            const std::string &peer_user_id,
            const api::v1::CipherSettings &cipher
        ) -> Result<api::v1::Chat>;

        auto ListChats() -> Result<std::vector<api::v1::Chat>>;

        auto DeleteChat(
            const std::string &chat_id
        ) -> Result<>;

        auto JoinChat(
            const std::string &chat_id
        ) -> Result<>;

        auto LeaveChat(
            const std::string &chat_id,
            bool both
        ) -> Result<>;

        auto SendPublicKey(
            const std::string &chat_id,
            const std::string &public_key
        ) -> Result<>;

        /*
         * TransferService
         */

        auto Upload(
            const std::string &chat_id,
            const std::string &transfer_id,
            const api::EncryptedData &data,
            const std::function<void(double)> &progress,
            std::stop_token stop
        ) -> Result<>;

        auto StartListening() -> void;

        auto StopListening() -> void;

    Q_SIGNALS:
        void StreamsReady();

        void Disconnected(
            std::string reason
        );

        void NotificationReceived(
            const api::v1::Notification &notification
        );

        void FragmentReceived(
            const api::v1::Fragment &fragment
        );

    private:
        class Impl;
        std::unique_ptr<Impl> impl_;
    };

} // namespace krypton::client::network

#endif //KRYPTON_CLIENT_GRPC_CLIENT_H
