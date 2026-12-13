#include <krypton/messaging/notifications.h>


namespace krypton::server::messaging {

    NotificationQueue::NotificationQueue() = default;

    auto NotificationQueue::Push(
        QueuedNotification notification
    ) -> bool {
        {
            std::lock_guard lock(queue_mutex_);

            if (closed_ || overflowed_) {
                return false;
            }

            if (queue_.size() >= kMaxEvents) {
                overflowed_ = true;
                queue_cv_.notify_all();

                return false;
            }

            queue_.push_back(std::move(notification));
        }

        queue_cv_.notify_one();

        return true;
    }

    auto NotificationQueue::WaitPop(
        std::chrono::milliseconds timeout
    ) -> NotificationQueue::PopResult {
        std::unique_lock lock(queue_mutex_);

        queue_cv_.wait_for(lock, timeout, [this] {
            return closed_ || overflowed_ || !queue_.empty();
        });

        return PopLocked();
    }

    auto NotificationQueue::PopLocked() -> NotificationQueue::PopResult {
        if (overflowed_) {
            return {
                .status = PopStatus::Overflowed,
                .notification = std::nullopt
            };
        }

        if (closed_ || queue_.empty()) {
            return {
                .status = closed_ ? PopStatus::Closed : PopStatus::Empty,
                .notification = std::nullopt
            };
        }

        auto notification = std::move(queue_.front());

        queue_.pop_front();

        return {
            .status = PopStatus::Ok,
            .notification = std::move(notification)
        };
    }

    auto NotificationQueue::Close() -> void {
        {
            std::lock_guard lock(queue_mutex_);

            closed_ = true;
        }

        queue_cv_.notify_all();
    }

    NotificationHub::NotificationHub() = default;

    auto NotificationHub::Subscribe(
        const std::string &user_id
    ) -> std::shared_ptr<NotificationQueue> {
        auto newQueue = std::make_shared<NotificationQueue>();

        std::shared_ptr<NotificationQueue> oldQueue;

        {
            std::lock_guard lock(mutex_);

            std::erase_if(active_streams_, [] (const auto &entry) {
                return entry.second.expired();
            });

            if (const auto iterator = active_streams_.find(user_id); iterator != active_streams_.end()) {
                oldQueue = iterator->second.lock();
            }

            active_streams_[user_id] = newQueue;
        }

        if (oldQueue) {
            oldQueue->Close();
        }

        return newQueue;
    }

    auto NotificationHub::Unsubscribe(
        const std::string &user_id,
        const std::shared_ptr<NotificationQueue> &queue
    ) -> void {
        if (queue) {
            queue->Close();
        }

        std::lock_guard lock(mutex_);

        if (const auto iterator = active_streams_.find(user_id); iterator != active_streams_.end()) {
            const auto current = iterator->second.lock();

            if (!current || current == queue) {
                active_streams_.erase(iterator);
            }
        }
    }

    auto NotificationHub::Publish(
        const std::string &user_id,
        QueuedNotification notification
    ) -> bool {
        std::shared_ptr<NotificationQueue> queue;

        {
            std::lock_guard lock(mutex_);

            const auto iterator = active_streams_.find(user_id);
            if (iterator == active_streams_.end()) {
                return false;
            }

            queue = iterator->second.lock();
            if (!queue) {
                active_streams_.erase(iterator);

                return false;
            }
        }

        return queue->Push(std::move(notification));
    }

    auto NotificationHub::NotifyContactsChanged(
        const std::string &user_id
    ) -> void {
        QueuedNotification notification;

        notification.payload.mutable_contacts_updated();

        Publish(user_id, std::move(notification));
    }

    auto NotificationHub::NotifyChatEvent(
        const std::string &user_id,
        const std::string &chat_id,
        api::v1::ChatUpdatedNotification::Type type
    ) -> void {
        QueuedNotification notification;

        auto *chat_updated_notification = notification.payload.mutable_chat_updated();
        chat_updated_notification->set_chat_id(chat_id);
        chat_updated_notification->set_type(type);

        Publish(user_id, std::move(notification));
    }

} // namespace krypton::server::messaging
