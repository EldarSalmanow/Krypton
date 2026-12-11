#ifndef KRYPTON_SERVER_USER_REPOSITORY_H
#define KRYPTON_SERVER_USER_REPOSITORY_H

#include <krypton/repositories/models.h>
#include <krypton/repositories/repository.h>

#include <utility>


namespace krypton::server::repositories {

    class UserRepository : public IRepository {
    public:
        explicit UserRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

    public:
        auto Register(
            const std::string &login,
            const std::string &password_hash,
            std::uint32_t ttl_minutes
        ) -> Session;

        auto FindCredentials(
            const std::string &login
        ) -> std::optional<Credentials>;

        auto ReplaceSession(
            const std::string &user_id,
            std::uint32_t ttl_minutes
        ) -> std::pair<std::string, std::vector<ChatPeer>>;

        auto FindSession(
            const std::string &token
        ) -> std::optional<Session>;

        auto RevokeSession(
            const std::string &token
        ) -> std::vector<ChatPeer>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_SERVER_USER_REPOSITORY_H
