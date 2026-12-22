#include <krypton/client/domain/key_exchange.h>

#include <krypton/api/cipher.h>
#include <krypton/core/bytes.h>
#include <krypton/core/digest/key_derivation.h>

#include <algorithm>
#include <span>
#include <utility>


namespace krypton::client {

    namespace {

        const core::DiffieHellmanService kDh({
            .p = core::BigInt(api::CHAT_DH_PRIME),
            .g = api::CHAT_DH_GENERATOR
        });
        constexpr std::size_t kSessionKeyBytes = 32;

    } // namespace

    SessionKey::SessionKey(const core::BigInt &secret) {
        auto bytes = core::math::EncodeBigEndian(secret, boost::multiprecision::msb(secret) / 8 + 1);

        auto material = core::TruncationKDF{}.DeriveKey(bytes, kSessionKeyBytes);

        core::SecureZeroBytes(bytes);

        std::copy_n(material.begin(), key_.size(), key_.begin());

        const auto step = std::span(material).subspan(key_.size(), sizeof(delta_));
        delta_ = core::LoadBigEndian<std::uint64_t>(step) | 1u;

        core::SecureZeroBytes(material);
    }

    SessionKey::~SessionKey() {
        core::SecureZeroBytes(key_);

        core::SecureZeroBytes({reinterpret_cast<std::uint8_t *>(&delta_), sizeof(delta_)});
    }

    auto SessionKey::Bytes() const -> std::span<const std::uint8_t> {
        return key_;
    }

    auto SessionKey::Delta() const -> std::uint64_t {
        return delta_;
    }

    KeyExchange::KeyExchange() {
        const auto [private_key, public_key] = kDh.GenerateKeyPair();
        private_key_ = private_key;

        const auto bytes = core::math::EncodeBigEndian(public_key, api::CHAT_DH_PUBLIC_KEY_BYTES);
        public_key_.assign(bytes.begin(), bytes.end());
    }

    auto KeyExchange::PublicKey() const -> const std::string & {
        return public_key_;
    }

    auto KeyExchange::Key() const -> SessionKeyPtr {
        return public_key_sent_ ? key_ : nullptr;
    }

    auto KeyExchange::IsPublicKeySent() const -> bool {
        return public_key_sent_;
    }

    auto KeyExchange::MarkPublicKeySent() -> void {
        public_key_sent_ = true;
    }

    auto KeyExchange::AcceptPublicKey(
        const std::string &peer
    ) -> Result<KeyUpdate> {
        if (peer.size() != api::CHAT_DH_PUBLIC_KEY_BYTES) {
            return Fail(ErrorCode::InvalidArgument, "Неверный размер публичного ключа");
        }

        if (peer == peer_public_key_) {
            return KeyUpdate::Unchanged;
        }

        auto key = TryInvoke([&] {
            const auto value = core::math::DecodeBigEndian({
                reinterpret_cast<const std::uint8_t *>(peer.data()), peer.size()
            });

            return std::make_shared<SessionKey>(kDh.ComputeSharedSecret(private_key_, value));
        });

        if (!key) {
            return tl::make_unexpected(key.error());
        }

        const bool replaced = key_ != nullptr;

        if (replaced) {
            public_key_sent_ = false;
        }

        peer_public_key_ = peer;
        key_ = std::move(*key);

        return replaced ? KeyUpdate::Replaced : KeyUpdate::Received;
    }

} // namespace krypton::client
