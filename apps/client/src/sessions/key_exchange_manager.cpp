#include <krypton/client/sessions/key_exchange_manager.h>

#include <krypton/core/digest/key_derivation.h>

namespace krypton::client {

    auto KeyExchangeManager::Get(const QString &chat) -> Exchange & {
        auto exchange = exchanges_.find(chat);
        if (exchange == exchanges_.end()) {
            auto pair = dh_.GenerateKeyPair(core::DiffieHellmanService::ChatParameters());
            auto encoded = dh_.EncodePublicKey(pair.public_key);
            exchange = exchanges_.insert(chat, {std::move(pair), std::move(encoded), {}, {}});
        }
        return *exchange;
    }

    auto KeyExchangeManager::Begin(const QString &chat) -> std::optional<std::string> {
        auto &exchange = Get(chat);
        if (exchange.state == State::Idle) {
            exchange.state = State::Sending;
            return exchange.encoded;
        }
        if (exchange.state == State::Sending) {
            exchange.state = State::Retry;
        }
        return std::nullopt;
    }

    auto KeyExchangeManager::Complete(const QString &chat, const std::string &offered, bool sent) -> bool {
        auto exchange = exchanges_.find(chat);
        if (exchange == exchanges_.end() || exchange->encoded != offered) {
            return false;
        }
        const bool retry = exchange->state == State::Retry;
        exchange->state = sent && !retry ? State::Sent : State::Idle;
        return retry;
    }

    auto KeyExchangeManager::Receive(const QString &chat, const std::string &peer) -> bool {
        auto &exchange = Get(chat);
        if (exchange.peer == peer && exchange.key) {
            return false;
        }
        auto key = dh_.DeriveSessionKey(exchange.own, dh_.DecodePublicKey(peer), chat.toStdString());
        exchange.key = SessionKey(new std::vector<std::uint8_t>(std::move(key)), [](auto *bytes) {
            core::WipeKey(*bytes);
            delete bytes;
        });
        if (!exchange.peer.empty()) {
            Resend(exchange);
        }
        exchange.peer = peer;
        return true;
    }

    auto KeyExchangeManager::Key(const QString &chat) const -> SessionKey {
        const auto exchange = exchanges_.constFind(chat);
        return exchange != exchanges_.cend() && exchange->state == State::Sent ? exchange->key : nullptr;
    }

    auto KeyExchangeManager::Resend(Exchange &exchange) -> void {
        exchange.state = exchange.state == State::Sending || exchange.state == State::Retry ? State::Retry : State::Idle;
    }

    auto KeyExchangeManager::Reconnect() -> void {
        for (auto &exchange : exchanges_) {
            Resend(exchange);
        }
    }

    auto KeyExchangeManager::Drop(const QString &chat) -> void { exchanges_.remove(chat); }
    auto KeyExchangeManager::Clear() -> void { exchanges_.clear(); }
}
