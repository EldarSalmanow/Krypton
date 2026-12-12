#include <krypton/client/keyring.h>

#include <krypton/api/protocol.h>
#include <krypton/core/asymmetric/diffie_hellman.h>
#include <krypton/core/digest/key_derivation.h>

#include <stdexcept>

namespace krypton::client {

    namespace {
        const core::DHParameters CHAT_GROUP{core::BigInt(api::CHAT_DH_PRIME), api::CHAT_DH_GENERATOR};
        constexpr std::size_t PRIVATE_KEY_BITS = 256;
        constexpr std::size_t SESSION_KEY_BYTES = 32;
    }

    struct Keyring::Exchange {
        core::BigInt private_key;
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
            auto pair = core::DiffieHellmanService::GenerateKeyPair(CHAT_GROUP, PRIVATE_KEY_BITS);
            const auto bytes = core::math::EncodeBigEndian(pair.public_key, api::CHAT_DH_PUBLIC_KEY_BYTES);
            std::string offer(reinterpret_cast<const char *>(bytes.data()), bytes.size());
            auto exchange = std::make_unique<Exchange>(Exchange{std::move(pair.private_key), std::move(offer), {}, {}});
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
        if (peer.size() != api::CHAT_DH_PUBLIC_KEY_BYTES) {
            throw std::invalid_argument("Invalid Diffie-Hellman public key size");
        }
        auto &exchange = Get(chat);
        if (exchange.peer == peer) {
            return false;
        }
        const auto public_key = core::math::DecodeBigEndian({
            reinterpret_cast<const std::uint8_t *>(peer.data()), peer.size()
        });
        const auto secret = core::DiffieHellmanService::ComputeSharedSecret(CHAT_GROUP, exchange.private_key, public_key);
        auto bytes = core::math::EncodeBigEndian(secret, boost::multiprecision::msb(secret) / 8 + 1);
        auto key = core::TruncationKDF{}.DeriveKey(bytes, SESSION_KEY_BYTES);
        core::WipeKey(bytes);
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
