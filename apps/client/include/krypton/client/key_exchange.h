#pragma once

#include <krypton/core/asymmetric/diffie_hellman.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>


namespace krypton::client {

    struct SessionKey {
        std::array<std::uint8_t, 16> key{};
        std::uint64_t delta{};

        ~SessionKey();
    };

    using SessionKeyPtr = std::shared_ptr<const SessionKey>;

    class KeyExchange {
    public:
        KeyExchange();

        [[nodiscard]] auto PublicKey() const -> const std::string & { return public_key_; }
        [[nodiscard]] auto Key() const -> SessionKeyPtr { return key_; }

        auto Accept(const std::string &peer) -> bool;

        bool sent = false;

    private:
        core::BigInt private_key_;
        std::string public_key_;
        std::string peer_;
        SessionKeyPtr key_;
    };

} // namespace krypton::client
