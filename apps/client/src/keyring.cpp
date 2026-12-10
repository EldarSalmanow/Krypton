#include <krypton/client/keyring.h>

#include <krypton/core/asymmetric/diffie_hellman.h>
#include <krypton/core/digest/key_derivation.h>

namespace krypton::client {

    struct Keyring::Exchange {
        core::DHKeyPair pair;
        std::string offer;
        std::string peer;
        Key key;
        State state = State::Idle;
    };

    Keyring::Keyring() = default;
    Keyring::~Keyring() = default;

    auto Keyring::Get(const std::string &chat) -> Exchange & {
        auto entry = chats_.find(chat);
        if (entry == chats_.end()) {
            auto pair = core::DiffieHellmanService{}.GenerateKeyPair(core::DiffieHellmanService::ChatParameters());
            auto offer = core::DiffieHellmanService::EncodePublicKey(pair.public_key);
            auto exchange = std::make_unique<Exchange>(Exchange{std::move(pair), std::move(offer), {}, {}});
            entry = chats_.emplace(chat, std::move(exchange)).first;
        }
        return *entry->second;
    }

    auto Keyring::Offer(const std::string &chat) -> std::optional<std::string> {
        auto &exchange = Get(chat);
        if (exchange.state == State::Idle) {
            exchange.state = State::Sending;
            return exchange.offer;
        }
        if (exchange.state == State::Sending) {
            exchange.state = State::Retry;
        }
        return std::nullopt;
    }

    auto Keyring::Sent(const std::string &chat, const std::string &offer, bool accepted) -> bool {
        const auto entry = chats_.find(chat);
        if (entry == chats_.end() || entry->second->offer != offer) {
            return false;
        }
        auto &state = entry->second->state;
        const bool retry = state == State::Retry;
        state = accepted && !retry ? State::Sent : State::Idle;
        return retry;
    }

    auto Keyring::Receive(const std::string &chat, const std::string &peer) -> bool {
        auto &exchange = Get(chat);
        if (exchange.peer == peer) {
            return false;
        }
        const auto public_key = core::DiffieHellmanService::DecodePublicKey(peer);
        auto key = core::DiffieHellmanService{}.DeriveSessionKey(exchange.pair, public_key, chat);
        if (!exchange.peer.empty()) {
            exchange.state = exchange.state == State::Sending || exchange.state == State::Retry
                ? State::Retry : State::Idle;
        }
        exchange.key = Key(new std::vector<std::uint8_t>(std::move(key)), [](auto *bytes) {
            core::WipeKey(*bytes);
            delete bytes;
        });
        exchange.peer = peer;
        return true;
    }

    auto Keyring::Find(const std::string &chat) const -> Key {
        const auto entry = chats_.find(chat);
        return entry != chats_.end() && entry->second->state == State::Sent ? entry->second->key : nullptr;
    }

    auto Keyring::Forget(const std::string &chat) -> void {
        chats_.erase(chat);
    }

    auto Keyring::Clear() -> void {
        chats_.clear();
    }

}
