#ifndef KRYPTON_BYTES_H
#define KRYPTON_BYTES_H

#include <array>
#include <concepts>
#include <cstdint>
#include <span>
#include <stdexcept>


namespace krypton::core {

    auto FillRandomBytes(std::span<std::uint8_t> bytes) -> void;

    auto SecureZeroBytes(std::span<std::uint8_t> bytes) noexcept -> void;

    auto AddToCounter(
        std::span<std::uint8_t> counter,
        std::uint64_t index,
        std::uint64_t step = 1
    ) -> void;

    template <std::unsigned_integral Word>
    constexpr auto LoadBigEndian(std::span<const std::uint8_t> bytes) -> Word {
        if (bytes.size() < sizeof(Word)) {
            throw std::invalid_argument("Not enough bytes to read a word");
        }

        Word word = 0;
        for (std::size_t i = 0; i < sizeof(Word); ++i) {
            word = static_cast<Word>((word << 8) | bytes[i]);
        }

        return word;
    }

    template <std::unsigned_integral Word>
    constexpr auto LoadLittleEndian(std::span<const std::uint8_t> bytes) -> Word {
        Word word = 0;
        for (std::size_t i = 0; i < sizeof(Word); ++i) {
            word |= static_cast<Word>(static_cast<Word>(bytes[i]) << (8 * i));
        }
        return word;
    }

    template <std::unsigned_integral Word>
    constexpr auto StoreLittleEndian(Word word, std::span<std::uint8_t> bytes) -> void {
        for (std::size_t i = 0; i < sizeof(Word); ++i) {
            bytes[i] = static_cast<std::uint8_t>(word >> (8 * i));
        }
    }

    template <std::unsigned_integral Word, std::size_t Count>
    constexpr auto LoadLittleEndian(
        std::span<const std::uint8_t> bytes
    ) -> std::array<Word, Count> {
        std::array<Word, Count> words{};
        for (std::size_t i = 0; i < words.size(); ++i) {
            words[i] = LoadLittleEndian<Word>(bytes.subspan(i * sizeof(Word)));
        }
        return words;
    }

    template <std::unsigned_integral Word, std::size_t Count>
    constexpr auto StoreLittleEndian(
        const std::array<Word, Count> &words,
        std::span<std::uint8_t> bytes
    ) -> void {
        for (std::size_t i = 0; i < words.size(); ++i) {
            StoreLittleEndian(words[i], bytes.subspan(i * sizeof(Word)));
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

#endif //KRYPTON_BYTES_H
