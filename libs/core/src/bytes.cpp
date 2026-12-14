#include <krypton/core/bytes.h>

#include "sodium_utils.h"

#include <boost/multiprecision/cpp_int.hpp>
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

    auto SecureZeroBytes(std::span<std::uint8_t> bytes) noexcept -> void {
        if (!bytes.empty()) {
            sodium_memzero(bytes.data(), bytes.size());
        }
    }

    auto AddToCounter(
        std::span<std::uint8_t> counter,
        std::uint64_t index,
        std::uint64_t step
    ) -> void {
        // Keep both halves of the product for a 128-bit counter.
        boost::multiprecision::uint128_t carry = index;
        carry *= step;

        for (std::size_t i = counter.size(); i > 0 && carry != 0; --i) {
            carry += counter[i - 1];
            counter[i - 1] = static_cast<std::uint8_t>(carry & 0xff);
            carry >>= 8;
        }
    }

} // namespace krypton::core
