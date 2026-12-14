#pragma once

#include <krypton/client/models.h>
#include <krypton/api/transfer.h>

#include <functional>
#include <span>
#include <stop_token>


namespace krypton::client {

    class Crypto {
    public:
        using Progress = std::function<void(double)>;

        static auto Encrypt(
            const Message &message,
            const wire::CipherSettings &settings,
            std::span<const std::uint8_t> key,
            const Progress &progress,
            std::stop_token stop
        ) -> api::EncryptedData;

        static auto Decrypt(
            api::EncryptedData encrypted,
            const wire::CipherSettings &settings,
            std::span<const std::uint8_t> key,
            const Progress &progress,
            std::stop_token stop
        ) -> Message;
    };

} // namespace krypton::client
