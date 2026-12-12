#ifndef KRYPTON_SERVER_NOTIFICATIONS_H
#define KRYPTON_SERVER_NOTIFICATIONS_H

#include <chat.pb.h>

#include <mutex>


namespace krypton::server::messaging {

    struct QueuedEvent {
        api::v1::ServerEvent payload;
        std::string senderConnectionId;
        std::string recipientConnectionId;
    };

    class EventQueue {
    public:
        enum class PopStatus {
            Ok,
            Empty,
            Closed,
            Overflowed
        };

        struct PopResult {
            PopStatus status = PopStatus::Empty;
            std::optional<QueuedEvent> event;
        };

        static constexpr std::size_t kMaxEvents = 256;

        bool push(QueuedEvent event);
        PopResult waitPop(std::chrono::milliseconds timeout);
        void close();

    private:
        PopResult popLocked();

        std::mutex mutex_;
        std::condition_variable cv_;
        std::deque<QueuedEvent> queue_;
        bool closed_ = false;
        bool overflowed_ = false;
    };

    class EventHub {
    public:
        std::shared_ptr<EventQueue> subscribe(const std::string &userId);
        void unsubscribe(const std::string &userId, const std::shared_ptr<EventQueue> &queue);

        bool publish(const std::string &userId, QueuedEvent event);
        void notifyContactsChanged(const std::string &userId);
        void notifyChatEvent(
            const std::string &userId,
            const std::string &chatId,
            api::v1::ChatEvent::Type type);

    private:
        std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<EventQueue>> activeStreams_;
    };

} // namespace krypton::server::messaging

#endif //KRYPTON_SERVER_NOTIFICATIONS_H
