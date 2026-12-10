#ifndef KRYPTON_AUTH_SERVICE_H
#define KRYPTON_AUTH_SERVICE_H

#include <krypton/config/config.h>
#include <krypton/core/digest/hash.h>
#include <krypton/events/events.h>
#include <../repositories/models.h>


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
            std::shared_ptr<events::EventSubscriptions> events
        );

    public:
        auto Register(
            const std::string &login,
            const std::string &password
        ) -> AuthResult;

        auto Login(
            const std::string &login,
            const std::string &password
        ) -> AuthResult;

        auto Authenticate(
            std::string_view token
        ) -> Session;

        auto Logout(
            const Session &session
        ) -> void;

    private:
        auto ReportDisconnects(
            const std::string &user_id,
            const std::vector<ChatRoom> &rooms
        ) -> void;

        config::SecurityConfig config_;
        std::shared_ptr<repositories::UserRepository> users_;
        std::shared_ptr<core::IHasher> hasher_;
        std::shared_ptr<events::EventSubscriptions> events_;
        std::string dummy_hash_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_AUTH_SERVICE_H
