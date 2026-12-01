#ifndef KRYPTON_EVENT_HUB_H
#define KRYPTON_EVENT_HUB_H

#include <krypton/domain/models.h>

#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>


namespace krypton::server::services {

    class EventSubscription {
    public:
        auto Next() -> std::optional<domain::ControlEvent>;

    private:
        friend class EventHub;

        std::mutex mutex_;
        std::deque<domain::ControlEvent> events_;
        bool overflow_ = false;
    };

    class EventHub {
    public:
        auto Subscribe(const std::string &user_id) -> std::shared_ptr<EventSubscription>;
        auto Publish(const std::string &user_id, domain::ControlEvent event) -> bool;

    private:
        std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<EventSubscription>> subscriptions_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_EVENT_HUB_H
