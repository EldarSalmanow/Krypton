#include <krypton/client/storage/history_store.h>

#include <QDir>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>


namespace krypton::client {
    namespace {
        auto Execute(QSqlQuery &query) -> void {
            if (!query.exec()) {
                throw std::runtime_error(query.lastError().text().toStdString());
            }
        }
        auto Row(const QSqlQuery &query) -> QVariantMap {
            const auto preview = query.value(4).toByteArray();
            return {{"id", query.value(0)}, {"outgoing", query.value(1).toBool()}, {"name", query.value(2)},
                    {"text", QString::fromUtf8(query.value(3).toByteArray())}, {"time", query.value(5).toString().mid(11, 5)},
                    {"preview", preview.isEmpty() ? QString{} : QString::fromLatin1("data:image/png;base64," + preview.toBase64())}};
        }
    } // namespace

    HistoryStore::HistoryStore() {
        worker_.setMaxThreadCount(1);
        worker_.setExpiryTimeout(-1);
    }

    auto HistoryStore::Open() -> void {
        if (database_.isOpen()) {
            return;
        }
        const auto folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (!QDir{}.mkpath(folder)) {
            throw std::runtime_error("Cannot create the local history directory");
        }
        database_ = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
        database_.setDatabaseName(folder + "/history.sqlite");
        if (!database_.open()) {
            throw std::runtime_error(database_.lastError().text().toStdString());
        }
        QSqlQuery query(database_);
        query.prepare(R"sql(
            CREATE TABLE IF NOT EXISTS messages (
                owner TEXT NOT NULL, chat TEXT NOT NULL, id TEXT NOT NULL,
                outgoing INTEGER NOT NULL, name TEXT NOT NULL, data BLOB NOT NULL, preview BLOB,
                created TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP, UNIQUE (owner, id)
            )
        )sql");
        Execute(query);
    }

    HistoryStore::~HistoryStore() {
        worker_.start([this] {
            const auto connection = database_.connectionName();
            database_ = {};
            QSqlDatabase::removeDatabase(connection);
        });
        worker_.waitForDone();
    }

    auto HistoryStore::Add(
        const QString &owner, const QString &chat, const QString &id,
        bool outgoing, const Message &message
    ) -> QVariantMap {
        Open();
        QSqlQuery query(database_);
        query.prepare("INSERT OR IGNORE INTO messages (owner, chat, id, outgoing, name, data, preview) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?) RETURNING id, outgoing, name, "
                      "CASE WHEN name = '' THEN data END, preview, created");
        query.addBindValue(owner);
        query.addBindValue(chat);
        query.addBindValue(id);
        query.addBindValue(outgoing);
        query.addBindValue(message.name.isNull() ? QStringLiteral("") : message.name);
        query.addBindValue(message.data.isNull() ? QByteArray("") : message.data);
        query.addBindValue(message.preview);
        Execute(query);
        return query.next() ? Row(query) : QVariantMap{};
    }

    auto HistoryStore::List(const QString &owner, const QString &chat) -> QVariantList {
        Open();
        QSqlQuery query(database_);
        query.prepare(R"sql(
            SELECT id, outgoing, name, CASE WHEN name = '' THEN data END, preview, created
            FROM messages WHERE owner = ? AND chat = ? ORDER BY rowid
        )sql");
        query.addBindValue(owner);
        query.addBindValue(chat);
        Execute(query);

        QVariantList messages;
        while (query.next()) {
            messages.append(Row(query));
        }
        return messages;
    }

    auto HistoryStore::Export(const QString &owner, const QString &id, const QUrl &path) -> void {
        Open();
        QSqlQuery query(database_);
        query.prepare("SELECT data FROM messages WHERE owner = ? AND id = ? AND name <> ''");
        query.addBindValue(owner);
        query.addBindValue(id);
        Execute(query);
        if (!query.next()) {
            throw std::runtime_error("Attachment not found");
        }
        const auto data = query.value(0).toByteArray();
        QSaveFile file(path.toLocalFile());
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            throw std::runtime_error(file.errorString().toStdString());
        }
    }
} // namespace krypton::client
