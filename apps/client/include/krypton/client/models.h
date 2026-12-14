#pragma once

#include <krypton/client/key_exchange.h>
#include <chat.pb.h>

#include <QByteArray>
#include <QString>

#include <optional>


namespace krypton::client {

    namespace wire = api::v1;

    struct Message {
        QString name;
        QByteArray data;
        QByteArray preview;

        [[nodiscard]] auto IsFile() const -> bool {
            return !name.isEmpty();
        }
    };

    struct Chat {
        wire::Chat info;
        std::optional<KeyExchange> exchange;

        [[nodiscard]] auto Key() const -> SessionKeyPtr {
            return exchange && exchange->sent ? exchange->Key() : nullptr;
        }
    };

} // namespace krypton::client
