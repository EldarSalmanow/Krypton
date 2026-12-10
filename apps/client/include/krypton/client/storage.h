#pragma once

#include <krypton/client/codec.h>

#include <QSqlDatabase>
#include <QThreadPool>
#include <QVariant>

namespace krypton::client {

    class Storage {
    public:
        Storage();
        ~Storage();

        auto Worker() -> QThreadPool &;
        auto Load(const QString &owner, const QString &chat) -> QVariantList;
        auto Save(const QString &owner, const QString &chat, const QString &id,
                  bool outgoing, const Codec::Message &message) -> QVariantMap;
        auto Export(const QString &owner, const QString &chat, const QString &id, const QUrl &file) -> void;

    private:
        auto Open() -> void;

        QThreadPool worker_;
        QSqlDatabase database_;
    };

}
