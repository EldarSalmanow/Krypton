#ifndef KRYPTON_CHAT_REPOSITORY_H
#define KRYPTON_CHAT_REPOSITORY_H

#include <krypton/repositories/repository.h>
#include <krypton/server/models.h>

#include <optional>
#include <vector>


namespace krypton::server::repositories {

    class ChatRepository final : public IRepository {
    public:
        explicit ChatRepository(
            std::shared_ptr<storage::IPostgresStorage> storage
        );

        auto Create(
            const User &user,
            const std::string &peer_id,
            CipherSettings cipher
        ) -> ChatRoom;
        auto Close(
            const User &user,
            const std::string &chat_id
        ) -> std::optional<ChatRoom>;
        auto SetConnected(
            const Session &session,
            const std::string &chat_id,
            bool connected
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

        static auto CloseForContact(
            pqxx::work &tx,
            const std::string &contact_id
        ) -> std::vector<ChatRoom>;
        static auto DisconnectSession(
            pqxx::work &tx,
            const std::string &token_digest
        ) -> std::vector<ChatRoom>;
    };

} // namespace krypton::server::repositories

#endif //KRYPTON_CHAT_REPOSITORY_H
