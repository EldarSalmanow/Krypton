#ifndef KRYPTON_BIT_OPERATIONS_H
#define KRYPTON_BIT_OPERATIONS_H

#include <cstdint>
#include <span>


namespace krypton::core {

    constexpr auto Xor(
        std::span<std::uint8_t> dst,
        std::span<const std::uint8_t> src
    ) -> void {
        for (std::size_t i = 0; i < dst.size(); ++i) {
            dst[i] ^= src[i];
        }
    }

    constexpr auto Xor(
        std::span<std::uint8_t> dst,
        std::span<const std::uint8_t> src1,
        std::span<const std::uint8_t> src2
    ) -> void {
        for (std::size_t i = 0; i < dst.size(); ++i) {
            dst[i] = src1[i] ^ src2[i];
        }
    }

} // namespace krypton::core

#endif //KRYPTON_BIT_OPERATIONS_H
