#include <krypton/client/repositories/message_repository.h>

#include <krypton/client/domain/transfer.h>

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QSqlError>
#include <QVariant>
#include <QSqlQuery>
#include <QUuid>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <limits>


namespace krypton::client::repositories {

    namespace {

        inline constexpr auto CREATE_MESSAGES = R"sql(
            CREATE TABLE IF NOT EXISTS messages (
                owner TEXT NOT NULL,
                chat TEXT NOT NULL,
                id TEXT NOT NULL,
                outgoing INTEGER NOT NULL,
                name TEXT NOT NULL,
                data BLOB NOT NULL,
                preview BLOB,
                created TEXT NOT NULL DEFAULT (datetime('now', 'localtime')),

                UNIQUE (owner, chat, id, outgoing)
            )
        )sql";

        inline constexpr auto LOAD_MESSAGES = R"sql(
            SELECT
                rowid,
                outgoing,
                name,
                CASE WHEN name = '' THEN data END,
                preview,
                created
            FROM
                messages
            WHERE
                owner = ? AND
                chat = ? AND
                rowid < ?
            ORDER BY
                rowid DESC
            LIMIT
                ?
        )sql";

        inline constexpr auto SAVE_MESSAGE = R"sql(
            INSERT INTO
                messages (owner, chat, id, outgoing, name, data, preview)
            VALUES
                (?, ?, ?, ?, ?, ?, ?)
            ON CONFLICT
                (owner, chat, id, outgoing) DO NOTHING
            RETURNING
                rowid,
                outgoing,
                name,
                CASE WHEN name = '' THEN data END,
                preview,
                created
        )sql";

        inline constexpr auto LOAD_ATTACHMENT = R"sql(
            SELECT
                data
            FROM
                messages
            WHERE
                owner = ? AND
                chat = ? AND
                rowid = ? AND
                name <> ''
        )sql";

        auto Execute(
            QSqlDatabase &database,
            const char *sql,
            const QVariantList &values = {}
        ) -> Result<QSqlQuery> {
            QSqlQuery query(database);

            if (!query.prepare(QString::fromUtf8(sql))) {
                return Fail(ErrorCode::Storage, query.lastError().text().toStdString());
            }

            for (const auto &value : values) {
                query.addBindValue(value);
            }

            if (!query.exec()) {
                return Fail(ErrorCode::Storage, query.lastError().text().toStdString());
            }

            return query;
        }

        auto Blob(
            const std::vector<std::uint8_t> &data
        ) -> QByteArray {
            if (data.empty()) {
                return QByteArray("");
            }

            return QByteArray::fromRawData(reinterpret_cast<const char *>(data.data()), data.size());
        }

        auto ReadEntry(
            const QSqlQuery &query
        ) -> MessageRecord {
            const auto preview = query.value(4).toByteArray();

            return {
                .row_id = query.value(0).toLongLong(),
                .outgoing = query.value(1).toBool(),
                .file_name = query.value(2).toString().toStdString(),
                .text = query.value(3).toByteArray().toStdString(),
                .preview = {preview.begin(), preview.end()},
                .created_at = query.value(5).toString().toStdString()
            };
        }

    } // namespace

    MessageRepository::MessageRepository(
        HistoryConfig config
    ) : config_(std::move(config)) {}

    MessageRepository::~MessageRepository() {
        Close();
    }

    auto MessageRepository::Open(
        const std::string &address,
        const std::string &user_id
    ) -> Result<> {
        Close();

        const QDir directory(config_.directory);

        if (config_.directory.empty() || !directory.mkpath(".")) {
            return Fail(ErrorCode::Storage, "Не удалось создать папку истории");
        }

        database_ = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
        database_.setDatabaseName(directory.filePath("messages.sqlite"));

        if (!database_.open()) {
            const auto error = database_.lastError();

            Close();

            return Fail(ErrorCode::Storage, error.text().toStdString());
        }

        if (const auto schema = Execute(database_, CREATE_MESSAGES); !schema) {
            Close();

            return tl::make_unexpected(schema.error());
        }

        owner_ = address + '\n' + user_id;

        spdlog::debug("MessageRepository opened");

        return {};
    }

    auto MessageRepository::Close() -> void {
        const auto name = database_.connectionName();

        database_ = {};
        owner_.clear();

        if (!name.isEmpty()) {
            QSqlDatabase::removeDatabase(name);
        }
    }

    auto MessageRepository::List(
        const std::string &chat_id,
        std::int64_t before
    ) -> Result<MessagePage> {
        const auto limit = config_.page_size;
        const auto cursor = before > 0 ? before : std::numeric_limits<std::int64_t>::max();

        auto query = Execute(database_, LOAD_MESSAGES, {
            QString::fromStdString(owner_),
            QString::fromStdString(chat_id),
            static_cast<qint64>(cursor),
            static_cast<int>(limit + 1)
        });

        if (!query) {
            return tl::make_unexpected(query.error());
        }

        MessagePage page;
        while (query->next()) {
            if (page.messages.size() == limit) {
                page.has_more = true;

                break;
            }

            page.messages.push_back(ReadEntry(*query));
        }

        if (query->lastError().isValid()) {
            return Fail(ErrorCode::Storage, query->lastError().text().toStdString());
        }

        std::reverse(page.messages.begin(), page.messages.end());

        spdlog::debug("Loaded {} messages", page.messages.size());

        return page;
    }

    auto MessageRepository::Save(
        const TransferId &id,
        const Message &message
    ) -> Result<std::optional<MessageRecord>> {
        auto query = Execute(database_, SAVE_MESSAGE, {
            QString::fromStdString(owner_),
            QString::fromStdString(id.chat_id),
            QString::fromStdString(id.value),
            id.outgoing,
            message.IsFile() ? QString::fromStdString(message.Name()) : QStringLiteral(""),
            Blob(message.Data()),
            Blob(message.Preview())
        });

        if (!query) {
            return tl::make_unexpected(query.error());
        }

        if (query->next()) {
            return std::optional{ReadEntry(*query)};
        }

        if (query->lastError().isValid()) {
            return Fail(ErrorCode::Storage, query->lastError().text().toStdString());
        }

        return std::optional<MessageRecord>{};
    }

    auto MessageRepository::ExportAttachment(
        const std::string &chat_id,
        std::int64_t row_id,
        const std::filesystem::path &path
    ) -> Result<> {
        auto query = Execute(database_, LOAD_ATTACHMENT, {
            QString::fromStdString(owner_),
            QString::fromStdString(chat_id),
            static_cast<qint64>(row_id)
        });

        if (!query) {
            return tl::make_unexpected(query.error());
        }

        if (query->next()) {
            const auto data = query->value(0).toByteArray();

            QSaveFile output(QFileInfo(path).filePath());

            if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
                return Fail(ErrorCode::Storage, output.errorString().toStdString());
            }

            return {};
        }

        if (query->lastError().isValid()) {
            return Fail(ErrorCode::Storage, query->lastError().text().toStdString());
        }

        return Fail(ErrorCode::NotFound, "Вложение отсутствует в истории");
    }

} // namespace krypton::client::repositories
