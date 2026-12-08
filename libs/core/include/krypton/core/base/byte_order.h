#ifndef KRYPTON_BYTE_ORDER_H
#define KRYPTON_BYTE_ORDER_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>


namespace krypton::core {

    template <typename WordT>
    constexpr auto LoadLittleEndian(std::span<const std::uint8_t> bytes) -> WordT {
        WordT word = 0;
        for (std::size_t i = 0; i < sizeof(WordT); ++i) {
            word |= static_cast<WordT>(static_cast<WordT>(bytes[i]) << (8 * i));
        }
        return word;
    }

    template <typename WordT>
    constexpr auto StoreLittleEndian(WordT word, std::span<std::uint8_t> bytes) -> void {
        for (std::size_t i = 0; i < sizeof(WordT); ++i) {
            bytes[i] = static_cast<std::uint8_t>(word >> (8 * i));
        }
    }

    template <typename WordT, std::size_t WordCount>
    constexpr auto LoadLittleEndianWords(
        std::span<const std::uint8_t> bytes
    ) -> std::array<WordT, WordCount> {
        std::array<WordT, WordCount> words{};
        for (std::size_t i = 0; i < words.size(); ++i) {
            words[i] = LoadLittleEndian<WordT>(bytes.subspan(i * sizeof(WordT), sizeof(WordT)));
        }
        return words;
    }

    template <typename WordT, std::size_t WordCount>
    constexpr auto StoreLittleEndianWords(
        const std::array<WordT, WordCount> &words,
        std::span<std::uint8_t> bytes
    ) -> void {
        for (std::size_t i = 0; i < words.size(); ++i) {
            StoreLittleEndian(words[i], bytes.subspan(i * sizeof(WordT), sizeof(WordT)));
        }
    }

} // namespace krypton::core

#endif //KRYPTON_BYTE_ORDER_H
