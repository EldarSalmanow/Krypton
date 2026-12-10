#include <krypton/client/storage.h>

#include <QDir>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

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
                {"id", query.value(0)}, {"outgoing", query.value(1).toBool()}, {"name", query.value(2)},
                {"text", QString::fromUtf8(query.value(3).toByteArray())},
                {"preview", preview.isEmpty() ? QString{} : QString::fromLatin1("data:image/png;base64," + preview.toBase64())},
                {"time", query.value(5).toString().mid(11, 5)}
            };
        }
    }

    Storage::Storage() {
        worker_.setMaxThreadCount(1);
        worker_.setExpiryTimeout(-1);
    }

    Storage::~Storage() {
        worker_.start([this] {
            const auto name = database_.connectionName();
            database_ = {};
            if (!name.isEmpty()) {
                QSqlDatabase::removeDatabase(name);
            }
        });
        worker_.waitForDone();
    }

    auto Storage::Worker() -> QThreadPool & {
        return worker_;
    }

    auto Storage::Open() -> void {
        if (database_.isOpen()) {
            return;
        }
        if (!database_.isValid()) {
            const auto path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            if (!QDir{}.mkpath(path)) {
                throw std::runtime_error("Не удалось создать папку истории");
            }
            database_ = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
            database_.setDatabaseName(path + "/messages.sqlite");
        }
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

    auto Storage::Load(const QString &owner, const QString &chat) -> QVariantList {
        Open();
        QSqlQuery query(database_);
        query.prepare(R"sql(
            SELECT id, outgoing, name, CASE WHEN name = '' THEN data END, preview, created
            FROM messages WHERE owner = ? AND chat = ? ORDER BY rowid
        )sql");
        query.addBindValue(owner);
        query.addBindValue(chat);
        Execute(query);
        QVariantList rows;
        while (query.next()) {
            rows.append(Row(query));
        }
        return rows;
    }

    auto Storage::Save(const QString &owner, const QString &chat, const QString &id, bool outgoing,
                       const Codec::Message &message) -> QVariantMap {
        Open();
        QSqlQuery query(database_);
        query.prepare(R"sql(
            INSERT OR IGNORE INTO messages (owner, chat, id, outgoing, name, data, preview)
            VALUES (?, ?, ?, ?, ?, ?, ?)
            RETURNING id, outgoing, name, CASE WHEN name = '' THEN data END, preview, created
        )sql");
        query.addBindValue(owner);
        query.addBindValue(chat);
        query.addBindValue(id);
        query.addBindValue(outgoing);
        query.addBindValue(message.name.isEmpty() ? QStringLiteral("") : message.name);
        query.addBindValue(message.data.isEmpty() ? QByteArray("") : message.data);
        query.addBindValue(Codec::Preview(message));
        Execute(query);
        return query.next() ? Row(query) : QVariantMap{};
    }

    auto Storage::Export(const QString &owner, const QString &chat, const QString &id, const QUrl &file) -> void {
        Open();
        QSqlQuery query(database_);
        query.prepare("SELECT data FROM messages WHERE owner = ? AND chat = ? AND id = ? AND name <> ''");
        query.addBindValue(owner);
        query.addBindValue(chat);
        query.addBindValue(id);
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

}
