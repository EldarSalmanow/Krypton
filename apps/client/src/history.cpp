#include <krypton/client/history.h>

#include <QDir>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

#include <limits>
#include <stdexcept>

namespace krypton::client {

    namespace {

        auto Execute(QSqlQuery &query) -> void {
            if (!query.exec()) {
                throw std::runtime_error(query.lastError().text().toStdString());
            }
        }

        auto Row(const QSqlQuery &query) -> QVariantMap {
            const auto preview = query.value(4).toByteArray();
            return {
                {"row", query.value(0)}, {"outgoing", query.value(1).toBool()}, {"name", query.value(2)},
                {"text", QString::fromUtf8(query.value(3).toByteArray())},
                {"preview", preview.isEmpty() ? QString{} : QString::fromLatin1("data:image/png;base64," + preview.toBase64())},
                {"time", query.value(5).toString().mid(11, 5)}
            };
        }
    }

    History::History(QString directory) : directory_(std::move(directory)) {
        if (directory_.isEmpty()) {
            directory_ = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        }
    }

    History::~History() {
        Close();
    }

    auto History::Close() -> void {
        const auto name = database_.connectionName();
        database_ = {};
        owner_.clear();

        if (!name.isEmpty()) {
            QSqlDatabase::removeDatabase(name);
        }
    }

    auto History::Open(const QString &owner) -> void {
        Close();
        owner_ = owner;
        if (!QDir{}.mkpath(directory_)) {
            throw std::runtime_error("Не удалось создать папку истории");
        }

        database_ = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
        database_.setDatabaseName(directory_ + "/messages.sqlite");
        if (!database_.open()) {
            throw std::runtime_error(database_.lastError().text().toStdString());
        }
        QSqlQuery query(database_);
        if (!query.exec(R"sql(
            CREATE TABLE IF NOT EXISTS messages (
                owner TEXT NOT NULL, chat TEXT NOT NULL, id TEXT NOT NULL,
                outgoing INTEGER NOT NULL, name TEXT NOT NULL, data BLOB NOT NULL, preview BLOB,
                created TEXT NOT NULL DEFAULT (datetime('now', 'localtime')),
                UNIQUE (owner, chat, id, outgoing)
            )
        )sql")) {
            database_.close();
            throw std::runtime_error(query.lastError().text().toStdString());
        }
    }

    auto History::Load(const QString &chat, qint64 before) -> Page {
        constexpr int PAGE_SIZE = 50;
        QSqlQuery query(database_);
        query.prepare(R"sql(
            SELECT rowid, outgoing, name, CASE WHEN name = '' THEN data END, preview, created
            FROM messages WHERE owner = ? AND chat = ? AND rowid < ?
            ORDER BY rowid DESC LIMIT ?
        )sql");
        query.addBindValue(owner_);
        query.addBindValue(chat);
        query.addBindValue(before > 0 ? before : std::numeric_limits<qint64>::max());
        query.addBindValue(PAGE_SIZE + 1);
        Execute(query);

        Page page;
        while (page.rows.size() < PAGE_SIZE && query.next()) {
            page.rows.prepend(Row(query));
        }
        page.has_more = page.rows.size() == PAGE_SIZE && query.next();
        return page;
    }

    auto History::Save(
        const QString &chat,
        const QString &id,
        bool outgoing,
        const Message &message
    ) -> QVariantMap {
        QSqlQuery query(database_);
        query.prepare(R"sql(
            INSERT OR IGNORE INTO messages (owner, chat, id, outgoing, name, data, preview)
            VALUES (?, ?, ?, ?, ?, ?, ?)
            RETURNING rowid, outgoing, name, CASE WHEN name = '' THEN data END, preview, created
        )sql");
        query.addBindValue(owner_);
        query.addBindValue(chat);
        query.addBindValue(id);
        query.addBindValue(outgoing);
        query.addBindValue(message.name.isEmpty() ? QStringLiteral("") : message.name);
        query.addBindValue(message.data.isEmpty() ? QByteArray("") : message.data);
        query.addBindValue(message.preview);
        Execute(query);
        return query.next() ? Row(query) : QVariantMap{};
    }

    auto History::Export(const QString &chat, qint64 row, const QUrl &file) -> void {
        QSqlQuery query(database_);
        query.prepare("SELECT data FROM messages WHERE owner = ? AND chat = ? AND rowid = ? AND name <> ''");
        query.addBindValue(owner_);
        query.addBindValue(chat);
        query.addBindValue(row);
        Execute(query);
        if (!query.next()) {
            throw std::runtime_error("Вложение отсутствует в истории");
        }
        QSaveFile output(file.toLocalFile());
        const auto data = query.value(0).toByteArray();
        if (!output.open(QIODevice::WriteOnly) || output.write(data) != data.size() || !output.commit()) {
            throw std::runtime_error(output.errorString().toStdString());
        }
    }

} // namespace krypton::client
