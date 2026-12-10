#ifndef KRYPTON_SERVER_USER_REPOSITORY_H
#define KRYPTON_SERVER_USER_REPOSITORY_H

#include <krypton/repositories/models.h>
#include <krypton/repositories/repository.h>

#include <optional>
#include <vector>


namespace krypton::server::repositories {

    class UserRepository : public IRepository {
    public:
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
        ) -> std::vector<ChatPeer>;

        auto FindSession(
            std::string token_digest
        ) -> std::optional<Session>;

        auto RevokeSession(
            const std::string &token_digest
        ) -> std::vector<ChatPeer>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_SERVER_USER_REPOSITORY_H
