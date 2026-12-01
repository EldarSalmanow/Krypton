#ifndef KRYPTON_POSTGRES_STORE_H
#define KRYPTON_POSTGRES_STORE_H

#include <krypton/config/config.h>
#include <krypton/domain/repositories.h>

#include <memory>


namespace krypton::server::repositories {

    class PostgresStore final :
        public domain::IUserRepository,
        public domain::IContactRepository,
        public domain::IChatRepository {
    public:
        explicit PostgresStore(config::DatabaseConfig config);
        ~PostgresStore() override;

        auto Register(
            const std::string &login, const std::string &hash, const std::string &token_digest,
            std::chrono::minutes ttl
        ) -> domain::User override;
        auto FindCredentials(const std::string &login) -> std::optional<domain::Credentials> override;
        auto OpenSession(const domain::User &user, const std::string &token_digest, std::chrono::minutes ttl)
            -> std::vector<domain::ChatRoom> override;
        auto FindSession(const std::string &token_digest) -> std::optional<domain::Session> override;
        auto CloseSession(const domain::Session &session) -> std::vector<domain::ChatRoom> override;

        auto Request(const domain::User &user, const std::string &target) -> domain::ContactRelation override;
        auto Respond(const domain::User &user, const std::string &request_id, bool accept)
            -> domain::ContactRelation override;
        auto Remove(const domain::User &user, const std::string &target)
            -> std::pair<domain::ContactRelation, std::vector<domain::ChatRoom>> override;
        auto ListContacts(const domain::User &user) -> std::vector<domain::ContactRelation> override;

        auto Create(const domain::User &user, const std::string &peer_id, domain::CipherSettings cipher)
            -> domain::ChatRoom override;
        auto Find(const domain::User &user, const std::string &chat_id) -> std::optional<domain::ChatRoom> override;
        auto ListChats(const domain::User &user) -> std::vector<domain::ChatRoom> override;
        auto Close(const domain::User &user, const std::string &chat_id) -> std::optional<domain::ChatRoom> override;
        auto SetConnected(const domain::Session &session, const std::string &chat_id, bool connected)
            -> std::optional<domain::ChatRoom> override;
        auto ClaimTransfer(const std::string &connection_id, const std::string &transfer_id) -> void override;

    private:
        class Pool;
        std::unique_ptr<Pool> pool_;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_POSTGRES_STORE_H
