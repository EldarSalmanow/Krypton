#ifndef KRYPTON_USER_REPOSITORY_H
#define KRYPTON_USER_REPOSITORY_H

#include <krypton/repositories/repository.h>
#include <krypton/server/models.h>

#include <optional>
#include <vector>


namespace krypton::server::repositories {

    class UserRepository final : public IRepository {
    public:
        struct Credentials {
            User user;
            std::string password_hash;
        };

        explicit UserRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

        auto Register(
            const std::string &login,
            const std::string &password_hash,
            const std::string &token_digest,
            std::uint32_t ttl_minutes
        ) -> User;
        auto FindCredentials(
            const std::string &login
        ) -> std::optional<Credentials>;
        auto ReplaceSession(
            const std::string &user_id,
            const std::string &token_digest,
            std::uint32_t ttl_minutes
        ) -> std::vector<ChatRoom>;
        auto FindSession(
            std::string token_digest
        ) -> std::optional<Session>;
        auto RevokeSession(
            const std::string &token_digest
        ) -> std::vector<ChatRoom>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_USER_REPOSITORY_H
