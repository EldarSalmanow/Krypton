#ifndef KRYPTON_CHAT_SERVICE_H
#define KRYPTON_CHAT_SERVICE_H

#include <krypton/broker/broker.h>
#include <krypton/domain/repositories.h>
#include <krypton/services/event_hub.h>


namespace krypton::server::services {

    class CipherUpload {
    public:
        CipherUpload(
            domain::ChatRoom room, std::string sender_id, const domain::CipherFragment &first,
            std::unique_ptr<broker::IPublisher> publisher
        );
        ~CipherUpload();

        auto Push(const domain::ChatRoom &room, const domain::CipherFragment &fragment) -> void;
        auto Finish(const domain::ChatRoom &room) -> bool;

    private:
        auto RequireSameConnections(const domain::ChatRoom &room) const -> void;
        auto PublishTerminal(domain::TransferState state) -> void;

        domain::ChatRoom room_;
        std::string sender_id_;
        std::string transfer_id_;
        std::uint64_t total_chunks_;
        std::uint64_t next_chunk_ = 0;
        bool aborted_ = false;
        bool published_ = false;
        bool finished_ = false;
        std::unique_ptr<broker::IPublisher> publisher_;
    };

    class ChatService {
    public:
        ChatService(
            std::shared_ptr<domain::IChatRepository> chats, std::shared_ptr<broker::ICipherBroker> broker,
            std::shared_ptr<EventHub> events
        );

        auto Create(const domain::User &user, const std::string &peer_id, domain::CipherSettings cipher)
            -> domain::ChatRoom;
        auto Close(const domain::User &user, const std::string &chat_id) -> void;
        auto SetConnected(const domain::Session &session, const std::string &chat_id, bool connected) -> void;
        auto List(const domain::User &user) -> std::vector<domain::ChatRoom>;
        auto ConnectedChat(const domain::Session &session, const std::string &chat_id) -> domain::ChatRoom;
        auto RelayDh(const domain::Session &session, domain::DhHandshakePacket packet) -> void;
        auto OpenUpload(const domain::Session &session, const domain::CipherFragment &first) -> CipherUpload;
        auto Subscribe(const domain::User &user) -> std::shared_ptr<EventSubscription>;
        auto Consume(const domain::User &user) -> std::unique_ptr<broker::IConsumer>;
        auto CanDeliver(const domain::Session &session, const broker::Delivery &delivery) -> bool;
        auto CanDeliver(const domain::Session &session, const domain::DhEvent &event) -> bool;

    private:
        std::shared_ptr<domain::IChatRepository> chats_;
        std::shared_ptr<broker::ICipherBroker> broker_;
        std::shared_ptr<EventHub> events_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_CHAT_SERVICE_H
