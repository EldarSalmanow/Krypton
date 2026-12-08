#include <krypton/core/base/random.h>

#include <krypton/core/private/sodium_init.h>

#include <sodium.h>

#include <stdexcept>


namespace krypton::core {

    auto detail::InitSodium() -> void {
        static const auto status = sodium_init();
        if (status < 0) {
            throw std::runtime_error("[ERROR] Could not initialize libsodium!");
        }
    }

    auto FillRandomBytes(
        std::span<std::uint8_t> bytes
    ) -> void {
        detail::InitSodium();
        if (!bytes.empty()) {
            randombytes_buf(bytes.data(), bytes.size());
        }
    }

} // namespace krypton::core
