#ifndef KRYPTON_CHAT_SERVICE_H
#define KRYPTON_CHAT_SERVICE_H

#include <krypton/events/broker.h>
#include <krypton/events/event_subscriptions.h>

#include <vector>


namespace krypton::server::repositories {
    class ChatRepository;
}

namespace krypton::server::services {

    class CipherUpload {
    public:
        CipherUpload(
            ChatRoom room,
            std::string sender_id,
            const CipherFragment &first,
            std::unique_ptr<events::IPublisher> publisher
        );
        ~CipherUpload();

        auto Push(
            const ChatRoom &room,
            const CipherFragment &fragment
        ) -> void;
        auto Finish(
            const ChatRoom &room
        ) -> bool;

    private:
        auto RequireSameConnections(
            const ChatRoom &room
        ) const -> void;
        auto PublishTerminal(
            TransferState state
        ) -> void;

        ChatRoom room_;
        std::string sender_id_;
        std::string transfer_id_;
        std::uint64_t total_chunks_;
        std::uint64_t next_chunk_ = 0;
        bool aborted_ = false;
        bool published_ = false;
        bool finished_ = false;
        std::unique_ptr<events::IPublisher> publisher_;
    };

    class ChatService {
    public:
        struct Subscription {
            std::shared_ptr<events::EventQueue> control;
            std::unique_ptr<events::IConsumer> consumer;
        };

        ChatService(
            std::shared_ptr<repositories::ChatRepository> chats,
            std::shared_ptr<events::ICipherBroker> broker,
            std::shared_ptr<events::EventSubscriptions> events
        );

        auto Create(
            const User &user,
            const std::string &peer_id,
            CipherSettings cipher
        ) -> ChatRoom;
        auto Close(
            const User &user,
            const std::string &chat_id
        ) -> void;
        auto SetConnected(
            const Session &session,
            const std::string &chat_id,
            bool connected
        ) -> void;
        auto List(
            const User &user
        ) -> std::vector<ChatRoom>;
        auto ConnectedChat(
            const Session &session,
            const std::string &chat_id
        ) -> ChatRoom;
        auto RelayDh(
            const Session &session,
            DhHandshakePacket packet
        ) -> void;
        auto OpenUpload(
            const Session &session,
            const CipherFragment &first
        ) -> CipherUpload;
        auto Subscribe(
            const User &user
        ) -> Subscription;
        auto CanDeliver(
            const Session &session,
            const events::Delivery &delivery
        ) -> bool;
        auto CanDeliver(
            const Session &session,
            const events::DhEvent &event
        ) -> bool;

    private:
        std::shared_ptr<repositories::ChatRepository> chats_;
        std::shared_ptr<events::ICipherBroker> broker_;
        std::shared_ptr<events::EventSubscriptions> events_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_CHAT_SERVICE_H
