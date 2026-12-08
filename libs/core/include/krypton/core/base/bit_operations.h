#ifndef KRYPTON_BIT_OPERATIONS_H
#define KRYPTON_BIT_OPERATIONS_H

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>


namespace krypton::core {

    enum class BitOrder {
        LsbToMsb,
        MsbToLsb
    };

    enum class IndexBase : std::uint8_t {
        ZeroBased = 0,
        OneBased = 1
    };

    constexpr auto GetBitCoordinates(
        std::uint64_t index,
        std::uint64_t total_bits,
        BitOrder bit_order
    ) -> std::pair<std::uint64_t, std::uint64_t> {
        const auto g_bit = (bit_order == BitOrder::MsbToLsb) ? index : (total_bits - 1 - index);

        return { g_bit >> 3, 7 - (g_bit & 7) };
    }

    constexpr auto ReadBit(
        std::span<const std::uint8_t> bytes,
        std::uint64_t index,
        std::uint64_t total_bits,
        BitOrder bit_order
    ) -> std::uint8_t {
        const auto [byte_idx, bit_pos] = GetBitCoordinates(index, total_bits, bit_order);

        return (bytes[byte_idx] >> bit_pos) & 1;
    }

    constexpr auto WriteBit(
        std::span<std::uint8_t> bytes,
        std::uint64_t index,
        std::uint64_t total_bits,
        BitOrder bit_order,
        std::uint8_t bit_val
    ) -> void {
        const auto [byte_idx, bit_pos] = GetBitCoordinates(index, total_bits, bit_order);

        bytes[byte_idx] &= ~(1 << bit_pos);
        bytes[byte_idx] |= ((bit_val & 1) << bit_pos);
    }

    constexpr void PermuteBits(
        std::span<const std::uint8_t> bytes,
        std::span<const std::uint64_t> p_block,
        BitOrder bit_order,
        IndexBase index_base,
        std::span<std::uint8_t> out
    ) {
        const auto out_bits_count = p_block.size();
        const auto in_bits_count  = bytes.size() << 3;
        const auto out_physical_bits = out.size() * 8;
        const auto base_offset = static_cast<std::uint64_t>(index_base);

        for (std::uint64_t i = 0; i < out_bits_count; ++i) {
            const auto bit_val = ReadBit(bytes, p_block[i] - base_offset, in_bits_count, bit_order);

            WriteBit(out, i, out_physical_bits, bit_order, bit_val);
        }
    }

    constexpr auto Extract6BitChunk(
        std::span<const std::uint8_t> bytes,
        std::uint64_t index
    ) -> std::uint8_t {
        if (bytes.size() != 6 || index > 7) {
            throw std::runtime_error("[ERROR] Invalid arguments for Extract6BitChunk!");
        }

        const auto bit_start = index * 6;
        const auto bit_index = bit_start >> 3;

        const std::uint16_t b1 = bytes[bit_index];
        const std::uint16_t b2 = (bit_index + 1 < bytes.size()) ? bytes[bit_index + 1] : 0;

        const std::uint16_t value = (b1 << 8) | b2;
        const auto shift = 10 - (bit_start % 8);

        return static_cast<std::uint8_t>((value >> shift) & 0x3F);
    }

    constexpr auto CircularShiftLeft(
        std::span<const std::uint8_t> bytes,
        std::uint64_t shift,
        std::uint64_t total_bits,
        std::span<std::uint8_t> out
    ) -> void {
        if (total_bits == 0) {
            return;
        }

        shift %= total_bits;

        for (std::uint64_t i = 0; i < total_bits; ++i) {
            const auto bit = ReadBit(bytes, (i + shift) % total_bits, total_bits, BitOrder::MsbToLsb);

            WriteBit(out, i, total_bits, BitOrder::MsbToLsb, bit);
        }
    }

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
