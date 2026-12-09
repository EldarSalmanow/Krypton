#pragma once

#include <krypton/client/models/ui_types.h>

#include <QSqlDatabase>
#include <QThreadPool>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

namespace krypton::client {

    class HistoryStore {
    public:
        HistoryStore();
        ~HistoryStore();
        auto Worker() -> QThreadPool & { return worker_; }

        auto Add(const QString &owner, const QString &chat, const QString &id,
                 bool outgoing, const Message &message) -> QVariantMap;
        auto List(const QString &owner, const QString &chat) -> QVariantList;
        auto Export(const QString &owner, const QString &id, const QUrl &path) -> void;

    private:
        auto Open() -> void;

        QSqlDatabase database_;
        QThreadPool worker_;
    };
}
