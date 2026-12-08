#include <krypton/core/symmetric/algorithms/mac_guffin_algorithm.h>

#include <krypton/core/base/bit_operations.h>
#include <krypton/core/base/byte_order.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>


namespace krypton::core {

    struct MacGuffinTraits {
        using Word = std::uint16_t;

        static constexpr std::size_t WORD_BYTES = sizeof(Word);
        static constexpr std::size_t BLOCK_BYTES = GeneralizedUnbalancedFeistelNetwork::BLOCK_BYTES;
        static constexpr std::size_t CONTROL_BYTES = BLOCK_BYTES - WORD_BYTES;
        static constexpr std::size_t CONTROL_WORDS = CONTROL_BYTES / WORD_BYTES;
        static constexpr std::size_t KEY_BYTES = 2 * BLOCK_BYTES;
        static constexpr std::size_t ROUNDS = 32;

        static constexpr std::array<std::array<std::uint8_t, 64>, 8> S_BOXES = {{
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
        static constexpr std::array<std::array<std::uint8_t, 6>, 8> S_BOX_INPUT_BITS = {{
            { 2,  5,  6,  9, 11, 13},
            { 1,  4,  7, 10,  8, 14},
            { 3,  6,  8, 13,  0, 15},
            {12, 14,  1,  2,  4, 10},
            { 0, 10,  3, 14,  6, 12},
            { 7,  8, 12, 15,  1,  5},
            { 9, 15,  5, 11,  2,  7},
            {11, 13,  0,  4,  3,  9}
        }};
    };

    using MacGuffinBlock = std::array<std::uint8_t, GeneralizedUnbalancedFeistelNetwork::BLOCK_BYTES>;

    GeneralizedUnbalancedFeistelNetwork::GeneralizedUnbalancedFeistelNetwork(
        std::unique_ptr<IKeyExpander> key_expander,
        std::unique_ptr<IRoundFunction> round_function
    ) : key_expander_(std::move(key_expander)),
        round_function_(std::move(round_function)) {}

    auto GeneralizedUnbalancedFeistelNetwork::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        MacGuffinBlock block{};
        std::copy_n(input.begin(), block.size(), block.begin());
        auto bytes = std::span(block);
        auto target = bytes.first<TARGET_BYTES>();
        const auto control = bytes.subspan<TARGET_BYTES>();

        for (const auto &round_key : round_keys_) {
            std::array<std::uint8_t, TARGET_BYTES> result{};
            round_function_->ProcessBlock(control, round_key, result);
            Xor(target, result);
            std::rotate(block.begin(), block.begin() + TARGET_BYTES, block.end());
        }

        std::copy(block.begin(), block.end(), output.begin());
    }

    auto GeneralizedUnbalancedFeistelNetwork::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        MacGuffinBlock block{};
        std::copy_n(input.begin(), block.size(), block.begin());
        auto bytes = std::span(block);
        auto target = bytes.first<TARGET_BYTES>();
        const auto control = bytes.subspan<TARGET_BYTES>();

        for (auto key = round_keys_.rbegin(); key != round_keys_.rend(); ++key) {
            std::rotate(block.begin(), block.end() - TARGET_BYTES, block.end());
            std::array<std::uint8_t, TARGET_BYTES> result{};
            round_function_->ProcessBlock(control, *key, result);
            Xor(target, result);
        }

        std::copy(block.begin(), block.end(), output.begin());
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetEncryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        round_keys_ = key_expander_->ExpandKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetDecryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        round_keys_ = key_expander_->ExpandKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::BlockSize() const -> std::size_t {
        return BLOCK_BYTES;
    }

    auto MacGuffinKeyExpander::ExpandKey(
        std::span<const std::uint8_t> base_key
    ) const -> std::vector<std::vector<std::uint8_t>> {
        if (base_key.size() != MacGuffinTraits::KEY_BYTES) {
            throw std::invalid_argument("[ERROR] MacGuffin requires a 16-byte key!");
        }

        constexpr auto block_bytes = MacGuffinTraits::BLOCK_BYTES;
        constexpr auto target_bytes = MacGuffinTraits::WORD_BYTES;
        constexpr auto subkey_bytes = MacGuffinTraits::CONTROL_BYTES;
        const std::array key_halves{base_key.first<block_bytes>(), base_key.last<block_bytes>()};
        const MacGuffinRoundFunction round_function;
        std::vector<std::vector<std::uint8_t>> round_keys(
            MacGuffinTraits::ROUNDS, std::vector<std::uint8_t>(subkey_bytes)
        );

        for (const auto half : key_halves) {
            MacGuffinBlock block{};
            std::copy(half.begin(), half.end(), block.begin());
            auto bytes = std::span(block);
            auto target = bytes.first<target_bytes>();
            const auto control = bytes.subspan<target_bytes>();

            // Each encryption uses the schedule updated by the previous step.
            for (auto &subkey : round_keys) {
                for (const auto &round_key : round_keys) {
                    std::array<std::uint8_t, target_bytes> result{};
                    round_function.ProcessBlock(control, round_key, result);
                    Xor(target, result);
                    std::rotate(block.begin(), block.begin() + target_bytes, block.end());
                }
                Xor(subkey, bytes.first<subkey_bytes>());
            }
        }
        return round_keys;
    }

    auto MacGuffinRoundFunction::ProcessBlock(
        std::span<const std::uint8_t> input_block,
        std::span<const std::uint8_t> round_key,
        std::span<std::uint8_t> output_block
    ) const -> void {
        using Word = MacGuffinTraits::Word;
        auto control = LoadLittleEndianWords<Word, MacGuffinTraits::CONTROL_WORDS>(input_block);
        const auto key_words = LoadLittleEndianWords<Word, MacGuffinTraits::CONTROL_WORDS>(round_key);
        for (std::size_t i = 0; i < control.size(); ++i) {
            control[i] ^= key_words[i];
        }

        Word result = 0;
        for (std::size_t box = 0; box < MacGuffinTraits::S_BOXES.size(); ++box) {
            const auto &positions = MacGuffinTraits::S_BOX_INPUT_BITS[box];
            std::size_t index = 0;
            for (std::size_t bit = 0; bit < positions.size(); ++bit) {
                const auto word = control[bit / 2];
                const auto value = (word >> positions[bit]) & 1u;
                index |= value << bit;
            }
            result |= static_cast<Word>(MacGuffinTraits::S_BOXES[box][index] << (2 * box));
        }

        StoreLittleEndian(result, output_block);
    }

    MacGuffinAlgorithm::MacGuffinAlgorithm()
        : network_(
            std::make_unique<MacGuffinKeyExpander>(),
            std::make_unique<MacGuffinRoundFunction>()
        ) {}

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

    auto MacGuffinAlgorithm::SetEncryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        network_.SetEncryptionKey(key);
    }

    auto MacGuffinAlgorithm::SetDecryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        network_.SetDecryptionKey(key);
    }

    auto MacGuffinAlgorithm::BlockSize() const -> std::size_t {
        return network_.BlockSize();
    }

} // namespace krypton::core
