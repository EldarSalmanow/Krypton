//
// Created by eldar on 21.11.2026.
//

#include <krypton/core/rc6_algorithm.h>

#include <algorithm>
#include <bit>
#include <limits>
#include <stdexcept>


namespace krypton::core {
    namespace {
        constexpr std::size_t WORD_BYTES = sizeof(std::uint32_t);
        constexpr int WORD_BITS = std::numeric_limits<std::uint32_t>::digits;
        constexpr int LOG_WORD_BITS = 5;
        constexpr std::size_t MAX_KEY_BYTES = 255;
        constexpr std::uint32_t P32 = 0xB7E15163;
        constexpr std::uint32_t Q32 = 0x9E3779B9;

        using Block = std::array<std::uint32_t, 4>;
        constexpr std::size_t BLOCK_BYTES = WORD_BYTES * std::tuple_size_v<Block>;

        auto LoadBlock(std::span<const std::uint8_t> input) -> Block {
            Block block{};
            for (std::size_t i = 0; i < block.size(); ++i) {
                for (std::size_t j = 0; j < WORD_BYTES; ++j) {
                    block[i] |= static_cast<std::uint32_t>(input[i * WORD_BYTES + j]) << (8 * j);
                }
            }
            return block;
        }

        auto StoreBlock(const Block &block, std::span<std::uint8_t> output) -> void {
            for (std::size_t i = 0; i < block.size(); ++i) {
                for (std::size_t j = 0; j < WORD_BYTES; ++j) {
                    output[i * WORD_BYTES + j] = static_cast<std::uint8_t>(block[i] >> (8 * j));
                }
            }
        }

        constexpr auto RotationAmount(std::uint32_t word) -> int {
            return static_cast<int>(word & (WORD_BITS - 1));
        }

        constexpr auto MixWord(std::uint32_t word) -> std::uint32_t {
            return std::rotl(word * (2u * word + 1u), LOG_WORD_BITS);
        }
    } // namespace

    auto RC6Algorithm::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        ValidateBlock(input, output);

        const auto &keys = *round_keys_;
        auto block = LoadBlock(input);
        auto &[a, b, c, d] = block;
        b += keys[0];
        d += keys[1];

        for (std::size_t i = 1; i <= ROUNDS; ++i) {
            const auto t = MixWord(b);
            const auto u = MixWord(d);
            a = std::rotl(a ^ t, RotationAmount(u)) + keys[2 * i];
            c = std::rotl(c ^ u, RotationAmount(t)) + keys[2 * i + 1];
            block = { b, c, d, a };
        }

        a += keys[2 * ROUNDS + 2];
        c += keys[2 * ROUNDS + 3];
        StoreBlock(block, output);
    }

    auto RC6Algorithm::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        ValidateBlock(input, output);

        const auto &keys = *round_keys_;
        auto block = LoadBlock(input);
        auto &[a, b, c, d] = block;
        c -= keys[2 * ROUNDS + 3];
        a -= keys[2 * ROUNDS + 2];

        for (std::size_t i = ROUNDS; i > 0; --i) {
            block = { d, a, b, c };
            const auto t = MixWord(b);
            const auto u = MixWord(d);
            c = std::rotr(c - keys[2 * i + 1], RotationAmount(t)) ^ u;
            a = std::rotr(a - keys[2 * i], RotationAmount(u)) ^ t;
        }

        d -= keys[1];
        b -= keys[0];
        StoreBlock(block, output);
    }

    auto RC6Algorithm::SetEncryptionKey(std::span<const std::uint8_t> key) -> void {
        if (key.size() > MAX_KEY_BYTES) {
            throw std::invalid_argument("[ERROR] RC6 key must be at most 255 bytes!");
        }

        std::array<std::uint32_t, (MAX_KEY_BYTES + WORD_BYTES - 1) / WORD_BYTES> key_words{};
        const auto word_count = std::max<std::size_t>(1, (key.size() + WORD_BYTES - 1) / WORD_BYTES);
        for (std::size_t i = 0; i < key.size(); ++i) {
            key_words[i / WORD_BYTES] |= static_cast<std::uint32_t>(key[i]) << (8 * (i % WORD_BYTES));
        }

        RoundKeys keys{};
        keys[0] = P32;
        for (std::size_t i = 1; i < keys.size(); ++i) {
            keys[i] = keys[i - 1] + Q32;
        }

        std::uint32_t a = 0;
        std::uint32_t b = 0;
        std::size_t i = 0;
        std::size_t j = 0;
        const auto iterations = 3 * std::max(word_count, keys.size());
        for (std::size_t step = 0; step < iterations; ++step) {
            a = keys[i] = std::rotl(keys[i] + a + b, 3);
            b = key_words[j] = std::rotl(key_words[j] + a + b, RotationAmount(a + b));
            i = (i + 1) % keys.size();
            j = (j + 1) % word_count;
        }
        round_keys_ = keys;
    }

    auto RC6Algorithm::SetDecryptionKey(std::span<const std::uint8_t> key) -> void {
        SetEncryptionKey(key);
    }

    auto RC6Algorithm::BlockSize() const -> std::size_t {
        return BLOCK_BYTES;
    }

    auto RC6Algorithm::ValidateBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        if (input.size() != BLOCK_BYTES || output.size() != BLOCK_BYTES) {
            throw std::invalid_argument("[ERROR] RC6 requires 16-byte blocks!");
        }
        if (!round_keys_) {
            throw std::runtime_error("[ERROR] Key is not set!");
        }
    }

} // namespace krypton::core
