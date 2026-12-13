#ifndef KRYPTON_SERVER_CHAT_SERVICE_H
#define KRYPTON_SERVER_CHAT_SERVICE_H

#include <krypton/repositories/models.h>
#include <krypton/services/notification_service.h>


namespace krypton::server::repositories {

    class ChatRepository;

}

namespace krypton::server::services {

    class ChatService {
    public:
        ChatService(
            std::shared_ptr<repositories::ChatRepository> chats,
            std::shared_ptr<NotificationService> notifications
        );

    public:
        auto Create(
            const User &user,
            const std::string &peer_id,
            const api::v1::CipherSettings &cipher
        ) -> ChatRoom;

        auto Delete(
            const User &user,
            const std::string &chat_id
        ) -> void;

        auto SetConnected(
            const Session &session,
            const std::string &chat_id,
            PresenceChange change
        ) -> void;

        auto List(
            const User &user
        ) -> std::vector<ChatRoom>;

        auto SendPublicKey(
            const User &user,
            const std::string &chat_id,
            const std::string &public_key
        ) -> void;

    private:
        std::shared_ptr<repositories::ChatRepository> chats_;
        std::shared_ptr<NotificationService> notifications_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_CHAT_SERVICE_H
