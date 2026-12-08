#include <krypton/events/events.h>
#include <krypton/server/error.h>

#include <utility>


namespace krypton::server::events {

    namespace {
        constexpr std::size_t MAX_CONTROL_EVENTS = 256;
    } // namespace

    auto EventQueue::Next() -> std::optional<ControlEvent> {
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

    auto EventQueue::Push(
        ControlEvent event
    ) -> bool {
        const std::lock_guard lock(mutex_);
        if (overflow_ || events_.size() >= MAX_CONTROL_EVENTS) {
            overflow_ = true;
            return false;
        }
        events_.push_back(std::move(event));
        return true;
    }

    auto EventSubscriptions::Subscribe(
        const std::string &user_id
    ) -> std::shared_ptr<EventQueue> {
        const std::lock_guard lock(mutex_);
        std::erase_if(subscriptions_, [](const auto &entry) { return entry.second.expired(); });
        if (subscriptions_.contains(user_id)) {
            throw Error(ErrorCode::AlreadyExists, "An event stream is already open for this user");
        }
        auto subscription = std::make_shared<EventQueue>();
        subscriptions_.emplace(user_id, subscription);
        return subscription;
    }

    auto EventSubscriptions::Send(
        const std::string &user_id,
        ControlEvent event
    ) -> bool {
        std::shared_ptr<EventQueue> subscription;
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
        return subscription->Push(std::move(event));
    }

    auto EventSubscriptions::ContactsChanged(
        const std::string &user_id
    ) -> void {
        api::v1::ServerEvent event;
        event.mutable_contacts_changed();
        Send(user_id, {std::move(event), {}, {}});
    }

    auto EventSubscriptions::ChatChanged(
        const std::string &user_id,
        const std::string &chat_id,
        api::v1::ChatLifecycleEvent::Type type
    ) -> void {
        api::v1::ServerEvent event;
        event.mutable_chat_event()->set_chat_id(chat_id);
        event.mutable_chat_event()->set_type(type);
        Send(user_id, {std::move(event), {}, {}});
    }

} // namespace krypton::server::events
