#include <krypton/client/key_exchange.h>

#include <krypton/api/cipher.h>
#include <krypton/core/bytes.h>
#include <krypton/core/digest/key_derivation.h>

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>


namespace krypton::client {

    namespace {

        const core::DiffieHellmanService kDh({core::BigInt(api::CHAT_DH_PRIME), api::CHAT_DH_GENERATOR});
        constexpr std::size_t kSessionKeyBytes = 32;

    } // namespace

    SessionKey::~SessionKey() {
        core::SecureZeroBytes(key);
        core::SecureZeroBytes({reinterpret_cast<std::uint8_t *>(&delta), sizeof(delta)});
    }

    KeyExchange::KeyExchange() {
        auto pair = kDh.GenerateKeyPair();
        private_key_ = std::move(pair.private_key);

        const auto bytes = core::math::EncodeBigEndian(pair.public_key, api::CHAT_DH_PUBLIC_KEY_BYTES);
        public_key_.assign(bytes.begin(), bytes.end());
    }

    auto KeyExchange::Accept(
        const std::string &peer
    ) -> bool {
        if (peer.size() != api::CHAT_DH_PUBLIC_KEY_BYTES) {
            throw std::invalid_argument("Неверный размер публичного ключа");
        }
        if (peer == peer_) {
            return false;
        }

        const auto public_key = core::math::DecodeBigEndian({
            reinterpret_cast<const std::uint8_t *>(peer.data()), peer.size()
        });
        const auto secret = kDh.ComputeSharedSecret(private_key_, public_key);
        auto session = std::make_shared<SessionKey>();

        auto bytes = core::math::EncodeBigEndian(secret, boost::multiprecision::msb(secret) / 8 + 1);
        auto material = core::TruncationKDF{}.DeriveKey(bytes, kSessionKeyBytes);
        core::SecureZeroBytes(bytes);

        std::copy_n(material.begin(), session->key.size(), session->key.begin());
        const auto step = std::span(material).subspan(session->key.size(), sizeof(session->delta));
        session->delta = core::LoadBigEndian<std::uint64_t>(step) | 1u;
        core::SecureZeroBytes(material);

        key_ = std::move(session);
        peer_ = peer;
        return true;
    }

} // namespace krypton::client
