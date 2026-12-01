#ifndef KRYPTON_AUTH_SERVICE_H
#define KRYPTON_AUTH_SERVICE_H

#include <krypton/config/config.h>
#include <krypton/domain/repositories.h>
#include <krypton/security/security.h>
#include <krypton/services/event_hub.h>


namespace krypton::server::services {

    class AuthService {
    public:
        AuthService(
            config::SecurityConfig config, std::shared_ptr<domain::IUserRepository> users,
            std::shared_ptr<security::IPasswordHasher> hasher, std::shared_ptr<security::ISessionTokens> tokens,
            std::shared_ptr<EventHub> events
        );

        auto Register(const std::string &login, const std::string &password) -> domain::AuthResult;
        auto Login(const std::string &login, const std::string &password) -> domain::AuthResult;
        auto Authenticate(std::string_view token) -> domain::Session;
        auto Logout(const domain::Session &session) -> void;

    private:
        auto ReportDisconnects(const std::string &user_id, const std::vector<domain::ChatRoom> &rooms) -> void;

        config::SecurityConfig config_;
        std::shared_ptr<domain::IUserRepository> users_;
        std::shared_ptr<security::IPasswordHasher> hasher_;
        std::shared_ptr<security::ISessionTokens> tokens_;
        std::shared_ptr<EventHub> events_;
        std::string dummy_hash_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_AUTH_SERVICE_H
