#include <krypton/core/symmetric/algorithms/mac_guffin_algorithm.h>

#include <krypton/core/bytes.h>

#include <array>
#include <stdexcept>
#include <utility>


namespace krypton::core {

    namespace {

        struct MacGuffinTraits {
            using Word = std::uint16_t;

            static constexpr std::size_t WORD_BYTES = sizeof(Word);
            static constexpr std::size_t BLOCK_BYTES = 4 * WORD_BYTES;
            static constexpr std::size_t ROUND_KEY_BYTES = 3 * WORD_BYTES;
            static constexpr std::size_t KEY_BYTES = 16;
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

        using Traits = MacGuffinTraits;
        using Word = Traits::Word;

        auto RoundValue(
            Word a, Word b, Word c,
            std::span<const std::uint8_t> key,
            const IRoundFunction &function
        ) -> Word {
            std::array<std::uint8_t, Traits::ROUND_KEY_BYTES> control{};
            std::array<std::uint8_t, Traits::WORD_BYTES> result{};

            StoreLittleEndian(std::array{a, b, c}, control);

            function.ProcessBlock(control, key, result);

            return LoadLittleEndian<Word>(result);
        }

    } // namespace

    GeneralizedUnbalancedFeistelNetwork::GeneralizedUnbalancedFeistelNetwork(
        std::unique_ptr<IKeyExpander> key_expander,
        std::unique_ptr<IRoundFunction> round_function
    ) : key_expander_(std::move(key_expander)),
        round_function_(std::move(round_function)) {
        if (!key_expander_ || !round_function_) {
            throw std::invalid_argument("Missing Feistel key expander or round function!");
        }
    }

    auto GeneralizedUnbalancedFeistelNetwork::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        if (input.size() != Traits::BLOCK_BYTES ||
            output.size() != Traits::BLOCK_BYTES ||
            round_keys_.empty()) {
            throw std::invalid_argument("Invalid MacGuffin block or missing key!");
        }

        auto block = LoadLittleEndian<Word, 4>(input);
        auto &[left, a, b, c] = block;

        for (std::size_t i = 0; i < round_keys_.size(); ++i) {
            left ^= RoundValue(a, b, c, round_keys_[i], *round_function_);

            block = { a, b, c, left };
        }

        StoreLittleEndian(block, output);
    }

    auto GeneralizedUnbalancedFeistelNetwork::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        if (input.size() != Traits::BLOCK_BYTES ||
            output.size() != Traits::BLOCK_BYTES ||
            round_keys_.empty()) {
            throw std::invalid_argument("Invalid MacGuffin block or missing key!");
        }

        auto block = LoadLittleEndian<Word, 4>(input);
        auto &[c, left, a, b] = block;

        for (std::size_t i = round_keys_.size(); i > 0; --i) {
            left ^= RoundValue(a, b, c, round_keys_[i - 1], *round_function_);

            block = { c, left, a, b };
        }

        StoreLittleEndian(block, output);
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetEncryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        SetKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetDecryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        SetKey(key);
    }

    auto GeneralizedUnbalancedFeistelNetwork::BlockSize() const -> std::size_t {
        return Traits::BLOCK_BYTES;
    }

    auto GeneralizedUnbalancedFeistelNetwork::SetKey(
        std::span<const std::uint8_t> key
    ) -> void {
        round_keys_ = key_expander_->ExpandKey(key);
;    }

    auto MacGuffinKeyExpander::ExpandKey(
        std::span<const std::uint8_t> base_key
    ) const -> std::vector<std::vector<std::uint8_t>> {
        if (base_key.size() != Traits::KEY_BYTES) {
            throw std::invalid_argument("MacGuffin requires a 16-byte key!");
        }

        const MacGuffinRoundFunction round_function;
        std::vector<std::vector<std::uint8_t>> round_keys(
            Traits::ROUNDS, std::vector<std::uint8_t>(Traits::ROUND_KEY_BYTES)
        );

        for (std::size_t half = 0; half < 2; ++half) {
            auto block = LoadLittleEndian<Word, 4>(
                base_key.subspan(half * Traits::BLOCK_BYTES, Traits::BLOCK_BYTES));
            auto &[left, a, b, c] = block;

            for (auto &subkey : round_keys) {
                for (const auto &key : round_keys) {
                    left ^= RoundValue(a, b, c, key, round_function);

                    block = { a, b, c, left };
                }

                std::array<std::uint8_t, Traits::ROUND_KEY_BYTES> bytes{};

                StoreLittleEndian(std::array{left, a, b}, bytes);

                Xor(subkey, bytes);
            }
        }

        return round_keys;
    }

    auto MacGuffinRoundFunction::ProcessBlock(
        std::span<const std::uint8_t> input_block,
        std::span<const std::uint8_t> round_key,
        std::span<std::uint8_t> output_block
    ) const -> void {
        if (input_block.size() != Traits::ROUND_KEY_BYTES ||
            round_key.size() != Traits::ROUND_KEY_BYTES ||
            output_block.size() != Traits::WORD_BYTES) {
            throw std::invalid_argument("Invalid MacGuffin round input, key or output size!");
        }

        auto [a, b, c] = LoadLittleEndian<Word, 3>(input_block);
        const auto [ka, kb, kc] = LoadLittleEndian<Word, 3>(round_key);

        a ^= ka;
        b ^= kb;
        c ^= kc;

        Word result = 0;
        for (std::size_t i = 0; i < Traits::S_BOXES.size(); ++i) {
            const auto &p = Traits::S_BOX_INPUT_BITS[i];

            const auto index =
                (((a >> p[0]) & 1u) << 0) |
                (((a >> p[1]) & 1u) << 1) |
                (((b >> p[2]) & 1u) << 2) |
                (((b >> p[3]) & 1u) << 3) |
                (((c >> p[4]) & 1u) << 4) |
                (((c >> p[5]) & 1u) << 5);

            result |= static_cast<Word>(Traits::S_BOXES[i][index] << (2 * i));
        }

        StoreLittleEndian(result, output_block);
    }

    MacGuffinAlgorithm::MacGuffinAlgorithm()
        : GeneralizedUnbalancedFeistelNetwork(
            std::make_unique<MacGuffinKeyExpander>(),
            std::make_unique<MacGuffinRoundFunction>()
          ) {}

} // namespace krypton::core
