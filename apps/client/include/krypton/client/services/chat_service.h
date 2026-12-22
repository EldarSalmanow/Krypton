#ifndef KRYPTON_CLIENT_CHAT_SERVICE_H
#define KRYPTON_CLIENT_CHAT_SERVICE_H

#include <krypton/client/network/grpc_client.h>
#include <krypton/client/services/transfer_service.h>

#include <map>


namespace krypton::client::services {

    class ChatService : public QObject {
        Q_OBJECT

    public:
        ChatService(
            network::GrpcClient &grpc,
            TransferService &transfers
        );

    public:
        auto CreateChat(
            const std::string &peer_user_id,
            const api::v1::CipherSettings &cipher
        ) -> void;

        auto ListChats() -> bool;

        auto DeleteChat(
            const std::string &chat_id
        ) -> void;

        auto JoinChat(
            const std::string &chat_id
        ) -> void;

        auto LeaveChat(
            const std::string &chat_id,
            bool both
        ) -> void;

        auto FindChat(
            const std::string &id
        ) -> Chat *;

        auto OnConnected() -> void;

        auto OnDisconnected() -> void;

        auto OnChatUpdated(
            const api::v1::ChatUpdatedNotification &update
        ) -> void;

        auto OnPublicKeyReceived(
            const api::v1::DhPublicKeyNotification &key
        ) -> void;

    Q_SIGNALS:
        void ChatsChanged(
            std::vector<ChatSummary> chats
        );

        void ChatCreated(
            std::string id
        );

        void ErrorOccurred(
            Error error
        );

    private:
        template<typename T>
        auto Check(
            const Result<T> &result
        ) -> bool;

        auto FindOrLoadChat(
            const std::string &id
        ) -> Chat *;

        auto PublishChats() -> void;

        auto ExchangeKeys(
            Chat &chat,
            const std::string *peer_key = nullptr
        ) -> void;

        auto OnFragmentReceived(
            const api::v1::Fragment &fragment
        ) -> void;

    private:
        network::GrpcClient &grpc_;
        TransferService &transfers_;
        std::map<std::string, Chat> chats_;
        bool connected_ = false;
    };

} // namespace krypton::client::services

#endif //KRYPTON_CLIENT_CHAT_SERVICE_H
