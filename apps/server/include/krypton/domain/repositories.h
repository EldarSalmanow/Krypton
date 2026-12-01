#ifndef KRYPTON_REPOSITORIES_H
#define KRYPTON_REPOSITORIES_H

#include <krypton/domain/models.h>

#include <chrono>
#include <optional>
#include <utility>


namespace krypton::server::domain {

    class IUserRepository {
    public:
        virtual ~IUserRepository() = default;

        virtual auto Register(
            const std::string &login, const std::string &hash, const std::string &token_digest,
            std::chrono::minutes ttl
        ) -> User = 0;
        virtual auto FindCredentials(const std::string &login) -> std::optional<Credentials> = 0;
        virtual auto OpenSession(
            const User &user, const std::string &token_digest, std::chrono::minutes ttl
        ) -> std::vector<ChatRoom> = 0;
        virtual auto FindSession(const std::string &token_digest) -> std::optional<Session> = 0;
        virtual auto CloseSession(const Session &session) -> std::vector<ChatRoom> = 0;
    };

    class IContactRepository {
    public:
        virtual ~IContactRepository() = default;

        virtual auto Request(const User &user, const std::string &target) -> ContactRelation = 0;
        virtual auto Respond(const User &user, const std::string &request_id, bool accept) -> ContactRelation = 0;
        virtual auto Remove(const User &user, const std::string &target)
            -> std::pair<ContactRelation, std::vector<ChatRoom>> = 0;
        virtual auto ListContacts(const User &user) -> std::vector<ContactRelation> = 0;
    };

    class IChatRepository {
    public:
        virtual ~IChatRepository() = default;

        virtual auto Create(const User &user, const std::string &peer_id, CipherSettings cipher) -> ChatRoom = 0;
        virtual auto Find(const User &user, const std::string &chat_id) -> std::optional<ChatRoom> = 0;
        virtual auto ListChats(const User &user) -> std::vector<ChatRoom> = 0;
        virtual auto Close(const User &user, const std::string &chat_id) -> std::optional<ChatRoom> = 0;
        virtual auto SetConnected(const Session &session, const std::string &chat_id, bool connected)
            -> std::optional<ChatRoom> = 0;
        virtual auto ClaimTransfer(const std::string &connection_id, const std::string &transfer_id) -> void = 0;
    };

} // namespace krypton::server::domain

#endif //KRYPTON_REPOSITORIES_H
