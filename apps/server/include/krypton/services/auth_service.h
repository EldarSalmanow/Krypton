#ifndef KRYPTON_SERVER_AUTH_SERVICE_H
#define KRYPTON_SERVER_AUTH_SERVICE_H

#include <krypton/core/digest/hash.h>

#include <krypton/config/config.h>
#include <krypton/services/notification_service.h>


namespace krypton::server::repositories {

    class UserRepository;

}

namespace krypton::server::services {

    class AuthService {
    public:
        AuthService(
            config::SecurityConfig config,
            std::shared_ptr<repositories::UserRepository> users,
            std::shared_ptr<core::IHasher> hasher,
            std::shared_ptr<NotificationService> notifications
        );

    public:
        auto Register(
            const std::string &login,
            const std::string &password
        ) -> Session;

        auto Login(
            const std::string &login,
            const std::string &password
        ) -> Session;

        auto Authenticate(
            const std::string &token
        ) -> Session;

        auto Logout(
            const Session &session
        ) -> void;

    private:
        auto NotifyPeersDisconnected(
            const std::vector<ChatPeer> &chats
        ) -> void;

    private:
        config::SecurityConfig config_;
        std::shared_ptr<repositories::UserRepository> users_;
        std::shared_ptr<core::IHasher> hasher_;
        std::shared_ptr<NotificationService> notifications_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_AUTH_SERVICE_H
