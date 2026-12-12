#include <krypton/messaging/notifications.h>

#include <utility>


namespace krypton::server::messaging {

    bool EventQueue::push(QueuedEvent event) {
        {
            std::lock_guard lock(mutex_);
            if (closed_ || overflowed_) {
                return false;
            }
            if (queue_.size() >= kMaxEvents) {
                overflowed_ = true;
                cv_.notify_all();
                return false;
            }
            queue_.push_back(std::move(event));
        }
        cv_.notify_one();
        return true;
    }

    EventQueue::PopResult EventQueue::waitPop(std::chrono::milliseconds timeout) {
        std::unique_lock lock(mutex_);
        cv_.wait_for(lock, timeout, [this] {
            return closed_ || overflowed_ || !queue_.empty();
        });
        return popLocked();
    }

    EventQueue::PopResult EventQueue::popLocked() {
        if (overflowed_) {
            return {PopStatus::Overflowed, std::nullopt};
        }
        if (queue_.empty()) {
            return {closed_ ? PopStatus::Closed : PopStatus::Empty, std::nullopt};
        }
        QueuedEvent event = std::move(queue_.front());
        queue_.pop_front();
        return {PopStatus::Ok, std::move(event)};
    }

    void EventQueue::close() {
        {
            std::lock_guard lock(mutex_);
            closed_ = true;
        }
        cv_.notify_all();
    }

    std::shared_ptr<EventQueue> EventHub::subscribe(const std::string &userId) {
        auto newQueue = std::make_shared<EventQueue>();
        std::shared_ptr<EventQueue> oldQueue;

        {
            std::lock_guard lock(mutex_);
            std::erase_if(activeStreams_, [](const auto &entry) {
                return entry.second.expired();
            });

            if (auto it = activeStreams_.find(userId); it != activeStreams_.end()) {
                oldQueue = it->second.lock();
            }
            activeStreams_[userId] = newQueue;
        }

        // Закрываем старую подписку вне мьютекса, чтобы предыдущий поток стрима сразу завершился
        if (oldQueue) {
            oldQueue->close();
        }
        return newQueue;
    }

    void EventHub::unsubscribe(const std::string &userId, const std::shared_ptr<EventQueue> &queue) {
        if (queue) {
            queue->close();
        }

        std::lock_guard lock(mutex_);
        auto it = activeStreams_.find(userId);
        if (it != activeStreams_.end()) {
            auto current = it->second.lock();
            if (!current || current == queue) {
                activeStreams_.erase(it);
            }
        }
    }

    bool EventHub::publish(const std::string &userId, QueuedEvent event) {
        std::shared_ptr<EventQueue> queue;
        {
            std::lock_guard lock(mutex_);
            auto it = activeStreams_.find(userId);
            if (it == activeStreams_.end()) {
                return false;
            }
            queue = it->second.lock();
            if (!queue) {
                activeStreams_.erase(it);
                return false;
            }
        }
        return queue->push(std::move(event));
    }

    void EventHub::notifyContactsChanged(const std::string &userId) {
        QueuedEvent event;
        event.payload.mutable_contacts_changed();
        publish(userId, std::move(event));
    }

    void EventHub::notifyChatEvent(
        const std::string &userId,
        const std::string &chatId,
        api::v1::ChatEvent::Type type)
    {
        QueuedEvent event;
        auto *chatEvent = event.payload.mutable_chat_event();
        chatEvent->set_chat_id(chatId);
        chatEvent->set_type(type);
        publish(userId, std::move(event));
    }

} // namespace krypton::server::messaging
