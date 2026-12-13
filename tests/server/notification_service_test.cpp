#include <krypton/services/chat_service.h>

#include <krypton/api/cipher.h>
#include <krypton/server/error.h>

#include <gtest/gtest.h>

#include <vector>


namespace krypton::server::services {

    namespace {

        using namespace std::chrono_literals;

        class Chats final : public repositories::ChatRepository {
        public:
            Chats() : ChatRepository(nullptr) {
                room.id = "35a1f8a2-7015-48ca-a819-4e07be35f035";
                room.creator.user.id = "alice";
                room.creator.connection_id = "first";
                room.peer.user.id = "bob";
                room.peer.connection_id = "second";
            }

            auto Find(const User &, const std::string &chat_id) -> std::optional<ChatRoom> override {
                EXPECT_EQ(chat_id, room.id);
                ++lookups;
                return room;
            }

            ChatRoom room;
            int lookups = 0;
        };

        class NotificationServiceTest : public testing::Test {
        protected:
            std::shared_ptr<Chats> chats = std::make_shared<Chats>();
            std::shared_ptr<messaging::NotificationHub> hub = std::make_shared<messaging::NotificationHub>();
            std::shared_ptr<NotificationService> notifications = std::make_shared<NotificationService>(hub, chats);
            ChatService service{chats, notifications};
            ChatRoom &room = chats->room;
            const std::string key = std::string(api::CHAT_DH_PUBLIC_KEY_BYTES, '\0');
        };

    } // namespace

    TEST_F(NotificationServiceTest, RejectsInvalidKeyBeforeLookingUpChat) {
        EXPECT_THROW(service.SendPublicKey(room.creator.user, room.id, "short"), Error);
        EXPECT_EQ(chats->lookups, 0);
    }

    TEST_F(NotificationServiceTest, RequiresRecipientSubscriptionForPublicKey) {
        EXPECT_THROW(service.SendPublicKey(room.creator.user, room.id, key), Error);
        EXPECT_EQ(chats->lookups, 1);
    }

    TEST_F(NotificationServiceTest, DeliversKeyToOtherParticipant) {
        const auto queue = hub->Subscribe(room.creator.user.id);
        service.SendPublicKey(room.peer.user, room.id, key);

        const auto result = queue->WaitPop(0ms);
        ASSERT_TRUE(result.notification);
        const auto &event = *result.notification;
        EXPECT_EQ(event.sender_connection_id, room.peer.connection_id);
        EXPECT_EQ(event.recipient_connection_id, room.creator.connection_id);
        ASSERT_TRUE(event.payload.has_dh_public_key());
        EXPECT_EQ(event.payload.dh_public_key().chat_id(), room.id);
        EXPECT_EQ(event.payload.dh_public_key().public_key(), key);
    }

    TEST_F(NotificationServiceTest, StreamSkipsOnlyTheStaleKey) {
        const auto &recipient = room.peer.user;
        const auto type = api::v1::ChatUpdatedNotification::PEER_JOINED;
        const std::string new_key(api::CHAT_DH_PUBLIC_KEY_BYTES, 'x');
        std::vector<api::v1::Notification> received;

        notifications->Stream(recipient, [&] {
            service.SendPublicKey(room.creator.user, room.id, key);
            room.creator.connection_id = "new";
            notifications->NotifyChatEvent(recipient.id, room.id, type);
            service.SendPublicKey(room.creator.user, room.id, new_key);
            notifications->NotifyContactsChanged(recipient.id);
        }, [] (bool has_event) {
            if (!has_event) {
                throw std::logic_error("Missing notification");
            }
        }, [&] (const auto &event) {
            received.push_back(event);
            return !event.has_contacts_updated();
        });

        ASSERT_EQ(received.size(), 3);
        ASSERT_TRUE(received[0].has_chat_updated());
        EXPECT_EQ(received[0].chat_updated().chat_id(), room.id);
        EXPECT_EQ(received[0].chat_updated().type(), type);
        ASSERT_TRUE(received[1].has_dh_public_key());
        EXPECT_EQ(received[1].dh_public_key().public_key(), new_key);
        EXPECT_TRUE(received[2].has_contacts_updated());
    }

} // namespace krypton::server::services
