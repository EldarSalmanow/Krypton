#pragma once

#include <krypton/client/models.h>

#include <QSqlDatabase>
#include <QUrl>
#include <QVariant>


namespace krypton::client {

    class History {
    public:
        struct Page {
            QVariantList rows;
            bool has_more = false;
        };

        explicit History(QString directory);
        ~History();

        auto Open(const QString &owner) -> void;
        auto Close() -> void;
        auto Load(const QString &chat, qint64 before) -> Page;
        auto Save(const QString &chat, const QString &id, bool outgoing, const Message &message) -> QVariantMap;
        auto Export(const QString &chat, qint64 row, const QUrl &file) -> void;

    private:
        QString directory_;
        QString owner_;
        QSqlDatabase database_;
    };

} // namespace krypton::client
