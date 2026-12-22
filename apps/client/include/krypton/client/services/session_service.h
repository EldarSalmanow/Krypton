#ifndef KRYPTON_CLIENT_SESSION_SERVICE_H
#define KRYPTON_CLIENT_SESSION_SERVICE_H

#include <krypton/client/repositories/message_repository.h>
#include <krypton/client/services/auth_service.h>
#include <krypton/client/services/chat_service.h>
#include <krypton/client/services/contact_service.h>


namespace krypton::client::services {

    class SessionService : public QObject {
        Q_OBJECT

    public:
        SessionService(
            NetworkConfig network,
            std::unique_ptr<repositories::MessageRepository> messages,
            TransferConfig transfers
        );

    public:
        ~SessionService() override;

    public:
        auto Register(
            const std::string &address,
            const std::string &login,
            const std::string &password
        ) -> void;

        auto Login(
            const std::string &address,
            const std::string &login,
            const std::string &password
        ) -> void;

        auto Logout() -> void;

        auto Reconnect() -> void;

        auto Contacts() const -> ContactService *;

        auto Chats() const -> ChatService *;

        auto LoadMessages(
            const std::string &id,
            std::int64_t before,
            std::uint64_t request
        ) -> void;

        auto SendText(
            const std::string &chat_id,
            const std::string &text
        ) -> void;

        auto SendFile(
            const std::string &chat_id,
            const std::filesystem::path &path
        ) -> void;

        auto SaveAttachment(
            const std::string &id,
            std::int64_t row,
            const std::filesystem::path &path
        ) -> void;

        auto CancelTransfer(
            TransferId id
        ) -> void;

    Q_SIGNALS:
        void TextAccepted(
            std::string chat_id,
            std::string text
        );

        void InviteSent(
            std::string login
        );

        void AccountChanged(
            std::string login
        );

        void OnlineChanged(
            bool online
        );

        void ContactsChanged(
            network::ContactList contacts
        );

        void ChatsChanged(
            std::vector<ChatSummary> chats
        );

        void ChatCreated(
            std::string id
        );

        void MessagesLoadFailed(
            std::uint64_t request
        );

        void MessagesLoaded(
            std::uint64_t request,
            std::int64_t before,
            repositories::MessagePage page
        );

        void MessageSaved(
            std::string chat,
            repositories::MessageRecord entry
        );

        void TransfersChanged(
            std::vector<TransferSummary> transfers
        );

        void ErrorOccurred(
            std::string error
        );

    private:
        template<typename T>
        auto Check(
            const Result<T> &result
        ) -> bool;

        auto ReportError(
            const Error &error
        ) -> void;

        auto StartSession(
            const std::string &address,
            const Result<api::v1::Contact> &account
        ) -> void;

        auto OnStreamsReady() -> void;

        auto Disconnect() -> void;

        auto OnNotificationReceived(
            const api::v1::Notification &event
        ) -> void;

        auto OnTransferCompleted(
            const TransferId &id,
            const Message &message
        ) -> void;

    private:
        AuthService auth_;
        std::unique_ptr<repositories::MessageRepository> messages_;
        TransferConfig config_;
        std::unique_ptr<TransferService> transfers_;
        std::unique_ptr<ContactService> contacts_;
        std::unique_ptr<ChatService> chats_;
        bool online_ = false;
    };

} // namespace krypton::client::services

#endif //KRYPTON_CLIENT_SESSION_SERVICE_H
