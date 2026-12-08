#ifndef KRYPTON_SERVER_CHAT_SERVICE_H
#define KRYPTON_SERVER_CHAT_SERVICE_H

#include <krypton/api/chat.h>
#include <krypton/events/events.h>
#include <krypton/events/message_broker.h>
#include <krypton/server/models.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>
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
            api::TransferSequence sequence,
            std::unique_ptr<events::IMessageProducer> producer
        );
        ~CipherUpload();

        auto Push(const ChatRoom &room, const api::v1::CipherFragment &fragment) -> void;
        auto Finish(const ChatRoom &room) -> void;

    private:
        auto RequireSameConnections(const ChatRoom &room) const -> void;
        auto Publish(const api::v1::CipherFragment &fragment) -> void;

        ChatRoom room_;
        std::string sender_id_;
        api::TransferSequence sequence_;
        bool published_ = false;
        bool finished_ = false;
        std::unique_ptr<events::IMessageProducer> producer_;
    };

    class UserEventStream {
    public:
        UserEventStream(
            std::shared_ptr<repositories::ChatRepository> chats,
            std::shared_ptr<events::EventQueue> control,
            std::unique_ptr<events::IMessageConsumer> consumer
        );

        auto Next(const Session &session, std::chrono::milliseconds timeout) -> std::optional<api::v1::ServerEvent>;
        auto Ack() -> void;

    private:
        auto CanDeliverControl(const Session &session, const events::ControlEvent &event) const -> bool;
        auto CanDeliverFragment(
            const Session &session,
            const api::v1::CipherFragment &fragment,
            const std::string &connection_id
        ) const -> bool;

        std::shared_ptr<repositories::ChatRepository> chats_;
        std::shared_ptr<events::EventQueue> control_;
        std::unique_ptr<events::IMessageConsumer> consumer_;
        std::optional<std::uint64_t> pending_ack_tag_;
    };

    class ChatService {
    public:
        ChatService(
            std::shared_ptr<repositories::ChatRepository> chats,
            std::shared_ptr<events::IMessageBroker> broker,
            std::shared_ptr<events::EventSubscriptions> events
        );

        auto Create(const User &user, const std::string &peer_id, core::CipherSettings cipher) -> ChatRoom;
        auto Close(const User &user, const std::string &chat_id) -> void;
        auto SetConnected(const Session &session, const std::string &chat_id, PresenceChange change) -> void;
        auto List(const User &user) -> std::vector<ChatRoom>;
        auto ConnectedChat(const Session &session, const std::string &chat_id) -> ChatRoom;
        auto RelayDh(const Session &session, const api::v1::DhPublicKey &packet) -> void;
        auto OpenUpload(const Session &session, const api::v1::CipherFragment &first) -> CipherUpload;
        auto Subscribe(const User &user) -> UserEventStream;

    private:
        std::shared_ptr<repositories::ChatRepository> chats_;
        std::shared_ptr<events::IMessageBroker> broker_;
        std::shared_ptr<events::EventSubscriptions> events_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_CHAT_SERVICE_H
