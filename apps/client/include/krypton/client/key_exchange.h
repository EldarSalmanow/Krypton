#pragma once

#include <krypton/core/asymmetric/diffie_hellman.h>

#include <memory>
#include <string>
#include <vector>


namespace krypton::client {

    using SessionKey = std::shared_ptr<const std::vector<std::uint8_t>>;

    class KeyExchange {
    public:
        KeyExchange();

        [[nodiscard]] auto PublicKey() const -> const std::string & { return public_key_; }
        [[nodiscard]] auto Key() const -> SessionKey { return key_; }

        auto Accept(const std::string &peer) -> bool;

        bool sent = false;

    private:
        core::BigInt private_key_;
        std::string public_key_;
        std::string peer_;
        SessionKey key_;
    };

} // namespace krypton::client
