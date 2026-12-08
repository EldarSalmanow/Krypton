#ifndef KRYPTON_EVENTS_H
#define KRYPTON_EVENTS_H

#include <chat.pb.h>
#include <krypton/config/config.h>

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>


namespace krypton::server::events {

    struct ControlEvent {
        api::v1::ServerEvent message;
        std::string sender_connection_id;
        std::string recipient_connection_id;
    };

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

        auto ContactsChanged(
            const std::string &user_id
        ) -> void;

        auto ChatChanged(
            const std::string &user_id,
            const std::string &chat_id,
            api::v1::ChatLifecycleEvent::Type type
        ) -> void;

    private:
        std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<EventQueue>> subscriptions_;
    };

} // namespace krypton::server::events

#endif //KRYPTON_EVENTS_H
