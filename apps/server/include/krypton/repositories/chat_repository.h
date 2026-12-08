#ifndef KRYPTON_CHAT_REPOSITORY_H
#define KRYPTON_CHAT_REPOSITORY_H

#include <krypton/repositories/repository.h>
#include <krypton/server/models.h>

#include <optional>
#include <vector>


namespace krypton::server::repositories {

    class ChatRepository : public IRepository {
    public:
        explicit ChatRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

    public:
        auto Create(
            const User &user,
            const std::string &peer_id,
            core::CipherSettings cipher
        ) -> ChatRoom;

        auto Close(
            const User &user,
            const std::string &chat_id
        ) -> std::optional<std::string>;

        auto SetConnected(
            const Session &session,
            const std::string &chat_id,
            PresenceChange change
        ) -> std::optional<ChatRoom>;

        auto List(
            const User &user
        ) -> std::vector<ChatRoom>;

        auto Find(
            const User &user,
            const std::string &chat_id
        ) -> std::optional<ChatRoom>;

        auto ClaimTransfer(
            const std::string &connection_id,
            const std::string &transfer_id
        ) -> void;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_CHAT_REPOSITORY_H
