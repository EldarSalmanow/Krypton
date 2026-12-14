#include <krypton/client/key_exchange.h>

#include <krypton/api/cipher.h>
#include <krypton/core/bytes.h>
#include <krypton/core/digest/key_derivation.h>


namespace krypton::client {

    namespace {

        const core::DHParameters kGroup{core::BigInt(api::CHAT_DH_PRIME), api::CHAT_DH_GENERATOR};
        constexpr std::size_t kPrivateKeyBits = 256;
        constexpr std::size_t kSessionKeyBytes = 32;

    } // namespace

    KeyExchange::KeyExchange() {
        auto pair = core::DiffieHellmanService::GenerateKeyPair(kGroup, kPrivateKeyBits);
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
        const auto secret = core::DiffieHellmanService::ComputeSharedSecret(kGroup, private_key_, public_key);
        auto bytes = core::math::EncodeBigEndian(secret, boost::multiprecision::msb(secret) / 8 + 1);
        auto key = core::TruncationKDF{}.DeriveKey(bytes, kSessionKeyBytes);
        core::SecureZeroBytes(bytes);

        key_ = SessionKey(new std::vector<std::uint8_t>(std::move(key)), [] (auto *data) {
            core::SecureZeroBytes(*data);
            delete data;
        });
        peer_ = peer;
        return true;
    }

} // namespace krypton::client
