#include <krypton/core/mac_guffin_algorithm.h>
#include <krypton/core/utils.h>

#include <algorithm>
#include <array>
#include <stdexcept>


namespace krypton::core {
    namespace {
        constexpr std::size_t WORD_BYTES = 2;
        constexpr std::size_t BLOCK_BYTES = 4 * WORD_BYTES;
        constexpr std::size_t ROUND_KEY_BYTES = 3 * WORD_BYTES;
        constexpr std::size_t KEY_BYTES = 2 * BLOCK_BYTES;
        constexpr std::size_t ROUNDS = 32;

        using Block = std::array<std::uint8_t, BLOCK_BYTES>;

        constexpr std::array<std::array<std::uint8_t, 64>, 8> S_BOX = {{
            {
                2, 0, 0, 3, 3, 1, 1, 0, 0, 2, 3, 0, 3, 3, 2, 1,
                1, 2, 2, 0, 0, 2, 2, 3, 1, 3, 3, 1, 0, 1, 1, 2,
                0, 3, 1, 2, 2, 2, 2, 0, 3, 0, 0, 3, 0, 1, 3, 1,
                3, 1, 2, 3, 3, 1, 1, 2, 1, 2, 2, 0, 1, 0, 0, 3
            },
            {
                3, 1, 1, 3, 2, 0, 2, 1, 0, 3, 3, 0, 1, 2, 0, 2,
                3, 2, 1, 0, 0, 1, 3, 2, 2, 0, 0, 3, 1, 3, 2, 1,
                0, 3, 2, 2, 1, 2, 3, 1, 2, 1, 0, 3, 3, 0, 1, 0,
                1, 3, 2, 0, 2, 1, 0, 2, 3, 0, 1, 1, 0, 2, 3, 3
            },
            {
                2, 3, 0, 1, 3, 0, 2, 3, 0, 1, 1, 0, 3, 0, 1, 2,
                1, 0, 3, 2, 2, 1, 1, 2, 3, 2, 0, 3, 0, 3, 2, 1,
                3, 1, 0, 2, 0, 3, 3, 0, 2, 0, 3, 3, 1, 2, 0, 1,
                3, 0, 1, 3, 0, 2, 2, 1, 1, 3, 2, 1, 2, 0, 1, 2
            },
            {
                1, 3, 3, 2, 2, 3, 1, 1, 0, 0, 0, 3, 3, 0, 2, 1,
                1, 0, 0, 1, 2, 0, 1, 2, 3, 1, 2, 2, 0, 2, 3, 3,
                2, 1, 0, 3, 3, 0, 0, 0, 2, 2, 3, 1, 1, 3, 3, 2,
                3, 3, 1, 0, 1, 1, 2, 3, 1, 2, 0, 1, 2, 0, 0, 2
            },
            {
                0, 2, 2, 3, 0, 0, 1, 2, 1, 0, 2, 1, 3, 3, 0, 1,
                2, 1, 1, 0, 1, 3, 3, 2, 3, 1, 0, 3, 2, 2, 3, 0,
                0, 3, 0, 2, 1, 2, 3, 1, 2, 1, 3, 2, 1, 0, 2, 3,
                3, 0, 3, 3, 2, 0, 1, 3, 0, 2, 1, 0, 0, 1, 2, 1
            },
            {
                2, 2, 1, 3, 2, 0, 3, 0, 3, 1, 0, 2, 0, 3, 2, 1,
                0, 0, 3, 1, 1, 3, 0, 2, 2, 0, 1, 3, 1, 1, 3, 2,
                3, 0, 2, 1, 3, 0, 1, 2, 0, 3, 2, 1, 2, 3, 1, 2,
                1, 3, 0, 2, 0, 1, 2, 1, 1, 0, 3, 0, 3, 2, 0, 3
            },
            {
                0, 3, 3, 0, 0, 3, 2, 1, 3, 0, 0, 3, 2, 1, 3, 2,
                1, 2, 2, 1, 3, 1, 1, 2, 1, 0, 2, 3, 0, 2, 1, 0,
                1, 0, 0, 3, 3, 3, 3, 2, 2, 1, 1, 0, 1, 2, 2, 1,
                2, 3, 3, 1, 0, 0, 2, 3, 0, 2, 1, 0, 3, 1, 0, 2
            },
            {
                3, 1, 0, 3, 2, 3, 0, 2, 0, 2, 3, 1, 3, 1, 1, 0,
                2, 2, 3, 1, 1, 0, 2, 3, 1, 0, 0, 2, 2, 3, 1, 0,
                1, 0, 3, 1, 0, 2, 1, 1, 3, 0, 2, 2, 2, 2, 0, 3,
                0, 3, 0, 2, 2, 3, 3, 0, 3, 1, 1, 1, 1, 0, 2, 3
            }
        }};

        // Each row selects two bits from each of the three control words, LSB first.
        constexpr std::array<std::array<std::uint8_t, 6>, 8> S_BOX_INPUT_BITS = {{
            { 2,  5,  6,  9, 11, 13},
            { 1,  4,  7, 10,  8, 14},
            { 3,  6,  8, 13,  0, 15},
            {12, 14,  1,  2,  4, 10},
            { 0, 10,  3, 14,  6, 12},
            { 7,  8, 12, 15,  1,  5},
            { 9, 15,  5, 11,  2,  7},
            {11, 13,  0,  4,  3,  9}
        }};

        auto LoadWord(std::span<const std::uint8_t> input) -> std::uint16_t {
            return static_cast<std::uint16_t>(input[0] | (input[1] << 8));
        }

        auto ApplyRound(Block &block, std::span<const std::uint8_t> round_key) -> void {
            auto bytes = std::span(block);
            std::array<std::uint8_t, WORD_BYTES> result{};
            MacGuffinRoundFunction{}.ProcessBlock(bytes.last<ROUND_KEY_BYTES>(), round_key, result);
            Xor(bytes.first<WORD_BYTES>(), result);
        }

        auto EncryptWithRoundKeys(
            Block &block,
            const std::vector<std::vector<std::uint8_t>> &round_keys
        ) -> void {
            for (const auto &round_key : round_keys) {
                ApplyRound(block, round_key);
                std::rotate(block.begin(), block.begin() + WORD_BYTES, block.end());
            }
        }
    } // namespace

    auto GeneralizedUnbalancedFeistelNetwork::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        ProcessBlock(input, output, true);
    }

    auto GeneralizedUnbalancedFeistelNetwork::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        ProcessBlock(input, output, false);
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetEncryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        round_keys_ = MacGuffinKeyExpander{}.ExpandKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetDecryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        SetEncryptionKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::BlockSize() const -> std::size_t {
        return BLOCK_BYTES;
    }

    auto GeneralizedUnbalancedFeistelNetwork::ProcessBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output,
        bool is_encrypt
    ) const -> void {
        if (input.size() != BLOCK_BYTES || output.size() != BLOCK_BYTES) {
            throw std::invalid_argument("[ERROR] MacGuffin requires 8-byte blocks!");
        }
        if (round_keys_.empty()) {
            throw std::runtime_error("[ERROR] Key is not set!");
        }

        Block block{};
        std::copy(input.begin(), input.end(), block.begin());
        if (is_encrypt) {
            EncryptWithRoundKeys(block, round_keys_);
        } else {
            for (auto key = round_keys_.rbegin(); key != round_keys_.rend(); ++key) {
                std::rotate(block.begin(), block.end() - WORD_BYTES, block.end());
                ApplyRound(block, *key);
            }
        }
        std::copy(block.begin(), block.end(), output.begin());
    }

    auto MacGuffinKeyExpander::ExpandKey(
        std::span<const std::uint8_t> base_key
    ) const -> std::vector<std::vector<std::uint8_t>> {
        if (base_key.size() != KEY_BYTES) {
            throw std::invalid_argument("[ERROR] MacGuffin requires a 16-byte key!");
        }

        std::vector<std::vector<std::uint8_t>> round_keys(ROUNDS, std::vector<std::uint8_t>(ROUND_KEY_BYTES));
        for (std::size_t offset = 0; offset < base_key.size(); offset += BLOCK_BYTES) {
            Block block{};
            std::copy_n(base_key.begin() + offset, BLOCK_BYTES, block.begin());

            // Carry the encrypted half forward and update the schedule after each encryption.
            for (auto &round_key : round_keys) {
                EncryptWithRoundKeys(block, round_keys);
                Xor(round_key, std::span(block).first<ROUND_KEY_BYTES>());
            }
        }
        return round_keys;
    }

    auto MacGuffinRoundFunction::ProcessBlock(
        std::span<const std::uint8_t> input_block,
        std::span<const std::uint8_t> round_key,
        std::span<std::uint8_t> output_block
    ) const -> void {
        if (input_block.size() != ROUND_KEY_BYTES || round_key.size() != ROUND_KEY_BYTES
            || output_block.size() != WORD_BYTES) {
            throw std::invalid_argument("[ERROR] MacGuffin round requires a 6-byte input and key and a 2-byte output!");
        }

        std::array<std::uint16_t, 3> control{};
        for (std::size_t i = 0; i < control.size(); ++i) {
            const auto offset = i * WORD_BYTES;
            control[i] = LoadWord(input_block.subspan(offset)) ^ LoadWord(round_key.subspan(offset));
        }

        std::uint16_t result = 0;
        for (std::size_t box = 0; box < S_BOX.size(); ++box) {
            const auto &input_bits = S_BOX_INPUT_BITS[box];
            std::size_t index = 0;
            for (std::size_t bit = 0; bit < input_bits.size(); ++bit) {
                index |= ((control[bit / 2] >> input_bits[bit]) & 1u) << bit;
            }
            result |= static_cast<std::uint16_t>(S_BOX[box][index] << (2 * box));
        }

        output_block[0] = static_cast<std::uint8_t>(result);
        output_block[1] = static_cast<std::uint8_t>(result >> 8);
    }

    auto MacGuffinAlgorithm::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        network_.EncryptBlock(input, output);
    }

    auto MacGuffinAlgorithm::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        network_.DecryptBlock(input, output);
    }

    auto MacGuffinAlgorithm::SetEncryptionKey(std::span<const std::uint8_t> key) -> void {
        network_.SetEncryptionKey(key);
    }

    auto MacGuffinAlgorithm::SetDecryptionKey(std::span<const std::uint8_t> key) -> void {
        network_.SetDecryptionKey(key);
    }

    auto MacGuffinAlgorithm::BlockSize() const -> std::size_t {
        return network_.BlockSize();
    }

} // namespace krypton::core
