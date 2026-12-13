#include <krypton/services/notification_service.h>

#include <krypton/server/error.h>


namespace krypton::server::services {

    namespace {

        using namespace std::chrono_literals;

        constexpr auto kPollTimeout = 200ms;

        class SubscriptionGuard {
        public:
            SubscriptionGuard(
                messaging::NotificationHub &hub,
                std::string user_id
            ) : notifications_(hub),
                user_id_(std::move(user_id)),
                queue_(notifications_.Subscribe(user_id_)) {}

            SubscriptionGuard(const SubscriptionGuard &) = delete;

        public:
            ~SubscriptionGuard() {
                notifications_.Unsubscribe(user_id_, queue_);
            }

        public:
            auto Queue() const -> messaging::NotificationQueue & {
                return *queue_;
            }

        public:
            auto operator=(const SubscriptionGuard &) -> SubscriptionGuard & = delete;

        private:
            messaging::NotificationHub &notifications_;
            std::string user_id_;
            std::shared_ptr<messaging::NotificationQueue> queue_;
        };

    } // namespace

    NotificationService::NotificationService(
        std::shared_ptr<messaging::NotificationHub> notifications,
        std::shared_ptr<repositories::ChatRepository> chats
    ) : notifications_(std::move(notifications)),
        chats_(std::move(chats)) {}

    auto NotificationService::NotifyContactsChanged(
        const std::string &user_id
    ) -> void {
        messaging::QueuedNotification notification;
        notification.payload.mutable_contacts_updated();

        notifications_->Publish(user_id, std::move(notification));
    }

    auto NotificationService::NotifyChatEvent(
        const std::string &user_id,
        const std::string &chat_id,
        api::v1::ChatUpdatedNotification::Type type
    ) -> void {
        messaging::QueuedNotification notification;

        auto *chat = notification.payload.mutable_chat_updated();
        chat->set_chat_id(chat_id);
        chat->set_type(type);

        notifications_->Publish(user_id, std::move(notification));
    }

    auto NotificationService::NotifyPublicKey(
        const ChatRoom &room,
        std::string_view sender_id,
        const std::string &public_key
    ) -> void {
        const auto &sender = room.Participant(sender_id);
        const auto &recipient = room.Other(sender_id);

        messaging::QueuedNotification notification;
        notification.sender_connection_id = sender.connection_id;
        notification.recipient_connection_id = recipient.connection_id;

        auto *key = notification.payload.mutable_dh_public_key();
        key->set_chat_id(room.id);
        key->set_public_key(public_key);

        if (!notifications_->Publish(recipient.user.id, std::move(notification))) {
            throw Error(ErrorCode::FailedPrecondition, "Peer notification stream unavailable");
        }
    }

    auto NotificationService::Stream(
        const User &user,
        const StreamReady &on_ready,
        const SessionKeeper &check_session,
        const NotificationWriter &write_next
    ) -> void {
        const SubscriptionGuard subscription(*notifications_, user.id);

        on_ready();

        while (true) {
            const auto [status, notification] = subscription.Queue().WaitPop(kPollTimeout);

            if (status == messaging::NotificationQueue::PopStatus::Closed) {
                return;
            }

            if (status == messaging::NotificationQueue::PopStatus::Overflowed) {
                throw Error(ErrorCode::ResourceExhausted, "Notification queue overflowed");
            }

            check_session(notification.has_value());

            if (notification && CanDeliver(user, *notification) && !write_next(notification->payload)) {
                return;
            }
        }
    }

    auto NotificationService::CanDeliver(
        const User &user,
        const messaging::QueuedNotification &notification
    ) const -> bool {
        if (!notification.payload.has_dh_public_key()) {
            return true;
        }

        const auto room = chats_->Find(user, notification.payload.dh_public_key().chat_id());

        return room && room->MatchesConnections(
            user.id,
            notification.recipient_connection_id,
            notification.sender_connection_id
        );
    }

} // namespace krypton::server::services
