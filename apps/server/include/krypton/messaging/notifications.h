#ifndef KRYPTON_SERVER_NOTIFICATIONS_H
#define KRYPTON_SERVER_NOTIFICATIONS_H

#include <notification.pb.h>

#include <mutex>


namespace krypton::server::messaging {

    struct QueuedNotification {
        api::v1::Notification payload;
        std::string sender_connection_id;
        std::string recipient_connection_id;
    };

    class NotificationQueue {
    public:
        enum class PopStatus {
            Ok,
            Empty,
            Closed,
            Overflowed
        };

        struct PopResult {
            PopStatus status = PopStatus::Empty;
            std::optional<QueuedNotification> notification;
        };

    public:
        static constexpr std::size_t kMaxEvents = 256;

    public:
        NotificationQueue();

    public:
        auto Push(
            QueuedNotification notification
        ) -> bool;

        auto WaitPop(
            std::chrono::milliseconds timeout
        ) -> PopResult;

        auto Close() -> void;

    private:
        auto PopLocked() -> PopResult;

    private:
        std::mutex queue_mutex_;
        std::condition_variable queue_cv_;
        std::deque<QueuedNotification> queue_;
        bool closed_ = false;
        bool overflowed_ = false;
    };

    class NotificationHub {
    public:
        NotificationHub();

    public:
        auto Subscribe(
            const std::string &user_id
        ) -> std::shared_ptr<NotificationQueue>;

        auto Unsubscribe(
            const std::string &user_id,
            const std::shared_ptr<NotificationQueue> &queue
        ) -> void;

        auto Publish(
            const std::string &user_id,
            QueuedNotification notification
        ) -> bool;

        auto NotifyContactsChanged(
            const std::string &user_id
        ) -> void;

        auto NotifyChatEvent(
            const std::string &user_id,
            const std::string &chat_id,
            api::v1::ChatUpdatedNotification::Type type
        ) -> void;

    private:
        std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<NotificationQueue>> active_streams_;
    };

} // namespace krypton::server::messaging

#endif //KRYPTON_SERVER_NOTIFICATIONS_H
