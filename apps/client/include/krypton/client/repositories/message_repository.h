#ifndef KRYPTON_CLIENT_MESSAGE_REPOSITORY_H
#define KRYPTON_CLIENT_MESSAGE_REPOSITORY_H

#include <krypton/client/app/config.h>
#include <krypton/client/domain/message.h>

#include <QSqlDatabase>

#include <optional>


namespace krypton::client {
    struct TransferId;
}


namespace krypton::client::repositories {

    struct MessageRecord {
        std::int64_t row_id;
        bool outgoing;
        std::string file_name;
        std::string text;
        std::vector<std::uint8_t> preview;
        std::string created_at;
    };

    struct MessagePage {
        std::vector<MessageRecord> messages;
        bool has_more = false;
    };

    class MessageRepository {
    public:
        explicit MessageRepository(
            HistoryConfig config
        );

        MessageRepository(
            const MessageRepository &other
        ) = delete;

        auto operator=(const MessageRepository &) -> MessageRepository & = delete;

    public:
        ~MessageRepository();

    public:
        auto Open(
            const std::string &address,
            const std::string &user_id
        ) -> Result<>;

        auto Close() -> void;

        auto List(
            const std::string &chat_id,
            std::int64_t before = 0
        ) -> Result<MessagePage>;

        auto Save(
            const TransferId &id,
            const Message &message
        ) -> Result<std::optional<MessageRecord>>;

        auto ExportAttachment(
            const std::string &chat_id,
            std::int64_t row_id,
            const std::filesystem::path &path
        ) -> Result<>;

    private:
        HistoryConfig config_;
        std::string owner_;
        QSqlDatabase database_;
    };

} // namespace krypton::client::repositories

#endif //KRYPTON_CLIENT_MESSAGE_REPOSITORY_H
