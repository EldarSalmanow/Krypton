#ifndef KRYPTON_CLIENT_KEY_EXCHANGE_H
#define KRYPTON_CLIENT_KEY_EXCHANGE_H

#include <krypton/core/asymmetric/diffie_hellman.h>

#include <krypton/client/utils/result.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>


namespace krypton::client {

    class SessionKey {
    public:
        explicit SessionKey(
            const core::BigInt &secret
        );

        SessionKey(
            const SessionKey &other
        ) = delete;

    public:
        ~SessionKey();

    public:
        auto Bytes() const -> std::span<const std::uint8_t>;

        auto Delta() const -> std::uint64_t;

    public:
        auto operator=(const SessionKey &) -> SessionKey & = delete;

    private:
        std::array<std::uint8_t, 16> key_{};
        std::uint64_t delta_{};
    };

    using SessionKeyPtr = std::shared_ptr<const SessionKey>;

    enum class KeyUpdate {
        Unchanged,
        Received,
        Replaced
    };

    class KeyExchange {
    public:
        KeyExchange();

    public:
        auto PublicKey() const -> const std::string &;

        auto Key() const -> SessionKeyPtr;

        auto IsPublicKeySent() const -> bool;

        auto MarkPublicKeySent() -> void;

        auto AcceptPublicKey(
            const std::string &peer
        ) -> Result<KeyUpdate>;

    private:
        core::BigInt private_key_;
        std::string public_key_;
        std::string peer_public_key_;
        SessionKeyPtr key_;
        bool public_key_sent_ = false;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_KEY_EXCHANGE_H
