#include <krypton/services/event_hub.h>


namespace krypton::server::services {
    using namespace domain;

    namespace {
        constexpr std::size_t MAX_CONTROL_EVENTS = 256;
    } // namespace

    auto EventSubscription::Next() -> std::optional<ControlEvent> {
        const std::lock_guard lock(mutex_);
        if (overflow_) {
            throw Error(ErrorCode::ResourceExhausted, "Event subscription overflow; refresh snapshots and reconnect");
        }
        if (events_.empty()) {
            return std::nullopt;
        }
        auto event = std::move(events_.front());
        events_.pop_front();
        return event;
    }

    auto EventHub::Subscribe(const std::string &user_id) -> std::shared_ptr<EventSubscription> {
        const std::lock_guard lock(mutex_);
        std::erase_if(subscriptions_, [](const auto &entry) { return entry.second.expired(); });
        if (subscriptions_.contains(user_id)) {
            throw Error(ErrorCode::AlreadyExists, "An event stream is already open for this user");
        }
        auto subscription = std::make_shared<EventSubscription>();
        subscriptions_.emplace(user_id, subscription);
        return subscription;
    }

    auto EventHub::Publish(const std::string &user_id, ControlEvent event) -> bool {
        std::shared_ptr<EventSubscription> subscription;
        {
            const std::lock_guard lock(mutex_);
            const auto it = subscriptions_.find(user_id);
            if (it == subscriptions_.end()) {
                return false;
            }
            subscription = it->second.lock();
            if (!subscription) {
                subscriptions_.erase(it);
                return false;
            }
        }
        const std::lock_guard lock(subscription->mutex_);
        if (subscription->overflow_ || subscription->events_.size() >= MAX_CONTROL_EVENTS) {
            subscription->overflow_ = true;
            return false;
        }
        subscription->events_.push_back(std::move(event));
        return true;
    }

} // namespace krypton::server::services
