#pragma once

#include <krypton/core/asymmetric/diffie_hellman.h>

#include <QHash>
#include <QString>

#include <memory>
#include <optional>

namespace krypton::client {

    using SessionKey = std::shared_ptr<const std::vector<std::uint8_t>>;

    class KeyExchangeManager {
    public:
        auto Begin(const QString &chat) -> std::optional<std::string>;
        auto Complete(const QString &chat, const std::string &offered, bool sent) -> bool;
        auto Receive(const QString &chat, const std::string &peer) -> bool;
        auto Key(const QString &chat) const -> SessionKey;
        auto Reconnect() -> void;
        auto Drop(const QString &chat) -> void;
        auto Clear() -> void;

    private:
        enum class State { Idle, Sending, Retry, Sent };
        struct Exchange {
            core::DHKeyPair own;
            std::string encoded;
            std::string peer;
            SessionKey key;
            State state = State::Idle;
        };

        auto Get(const QString &chat) -> Exchange &;
        static auto Resend(Exchange &exchange) -> void;

        core::DiffieHellmanService dh_;
        QHash<QString, Exchange> exchanges_;
    };
}
