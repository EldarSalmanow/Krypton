#ifndef KRYPTON_SERVER_NOTIFICATION_SERVICE_H
#define KRYPTON_SERVER_NOTIFICATION_SERVICE_H

#include <krypton/messaging/notifications.h>
#include <krypton/repositories/chat_repository.h>

#include <notification.pb.h>

#include <functional>
#include <string_view>


namespace krypton::server::services {

    class NotificationService {
    public:
        using StreamReady = std::function<void()>;
        using SessionKeeper = std::function<void(bool has_event)>;
        using NotificationWriter = std::function<bool(const api::v1::Notification &)>;

    public:
        NotificationService(
            std::shared_ptr<messaging::NotificationHub> notifications,
            std::shared_ptr<repositories::ChatRepository> chats
        );

    public:
        auto NotifyContactsChanged(
            const std::string &user_id
        ) -> void;

        auto NotifyChatEvent(
            const std::string &user_id,
            const std::string &chat_id,
            api::v1::ChatUpdatedNotification::Type type
        ) -> void;

        auto NotifyPublicKey(
            const ChatRoom &room,
            std::string_view sender_id,
            const std::string &public_key
        ) -> void;

        auto Stream(
            const User &user,
            const StreamReady &on_ready,
            const SessionKeeper &keep_alive,
            const NotificationWriter &write_next
        ) -> void;

    private:
        auto CanDeliver(
            const User &user,
            const messaging::QueuedNotification &notification
        ) const -> bool;

    private:
        std::shared_ptr<messaging::NotificationHub> notifications_;
        std::shared_ptr<repositories::ChatRepository> chats_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_NOTIFICATION_SERVICE_H
