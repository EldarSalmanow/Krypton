#ifndef KRYPTON_EVENT_SUBSCRIPTIONS_H
#define KRYPTON_EVENT_SUBSCRIPTIONS_H

#include <krypton/server/models.h>

#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <variant>


namespace krypton::server::events {

    struct ContactEvent {
        enum class Type { RequestReceived, RequestAccepted, RequestRejected, ContactRemoved };

        Type type;
        User user;
        std::string request_id;
    };

    struct ChatEvent {
        enum class Type { Created, Closed, PeerJoined, PeerLeft };

        Type type;
        ChatRoom room;
    };

    struct DhEvent {
        DhHandshakePacket packet;
        std::string sender_connection_id;
        std::string recipient_connection_id;
    };

    using ControlEvent = std::variant<ContactEvent, ChatEvent, DhEvent>;

    class EventQueue {
    public:
        auto Next() -> std::optional<ControlEvent>;

        auto Push(
            ControlEvent event
        ) -> bool;

    private:
        std::mutex mutex_;
        std::deque<ControlEvent> events_;
        bool overflow_ = false;
    };

    class EventSubscriptions {
    public:
        auto Subscribe(
            const std::string &user_id
        ) -> std::shared_ptr<EventQueue>;
        auto Send(
            const std::string &user_id,
            ControlEvent event
        ) -> bool;

    private:
        std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<EventQueue>> subscriptions_;
    };

} // namespace krypton::server::events

#endif //KRYPTON_EVENT_SUBSCRIPTIONS_H
