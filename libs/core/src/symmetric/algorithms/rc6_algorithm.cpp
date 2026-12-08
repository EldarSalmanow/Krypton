#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>

#include <krypton/core/base/byte_order.h>

#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>


namespace krypton::core {

    template <std::size_t WordBits, std::size_t Rounds, std::size_t MaxKeyBytes>
    struct RC6AlgorithmTraits;

    template <std::size_t MaxKeyBytes>
    struct RC6AlgorithmTraits<32, 20, MaxKeyBytes> {
        using Word = std::uint32_t;

        static constexpr std::size_t WORD_BYTES = sizeof(Word);
        static constexpr std::size_t BLOCK_WORDS = 4;
        static constexpr std::size_t BLOCK_BYTES = BLOCK_WORDS * WORD_BYTES;

        static constexpr int LOG_WORD_BITS = 5;
        static constexpr Word ROTATION_MASK = (1u << LOG_WORD_BITS) - 1;

        static constexpr std::size_t ROUNDS = 20;
        static constexpr std::size_t OUTPUT_SUBKEY_OFFSET = 2 * ROUNDS + 2;
        static constexpr std::size_t SUBKEY_COUNT = OUTPUT_SUBKEY_OFFSET + 2;
        static constexpr std::size_t MAX_KEY_BYTES = MaxKeyBytes;
        static constexpr Word P32 = 0xB7E15163;
        static constexpr Word Q32 = 0x9E3779B9;
    };

    using RC6Traits = RC6AlgorithmTraits<32, 20, 255>;

    auto RC6KeyExpander::ExpandKey(
        std::span<const std::uint8_t> base_key
    ) const -> std::vector<std::vector<std::uint8_t>> {
        if (base_key.size() > RC6Traits::MAX_KEY_BYTES) {
            throw std::invalid_argument("[ERROR] RC6 key must be at most 255 bytes!");
        }

        using Word = RC6Traits::Word;
        constexpr auto word_bytes = RC6Traits::WORD_BYTES;
        const auto key_word_count = std::max<std::size_t>(1, (base_key.size() + word_bytes - 1) / word_bytes);
        std::vector<Word> key_words(key_word_count);
        for (std::size_t i = 0; i < base_key.size(); ++i) {
            const auto shift = 8 * (i % word_bytes);

            key_words[i / word_bytes] |= static_cast<Word>(base_key[i]) << shift;
        }

        std::array<Word, RC6Traits::SUBKEY_COUNT> subkeys{};
        subkeys[0] = RC6Traits::P32;
        for (std::size_t i = 1; i < subkeys.size(); ++i) {
            subkeys[i] = subkeys[i - 1] + RC6Traits::Q32;
        }

        Word a = 0;
        Word b = 0;
        std::size_t subkey_index = 0;
        std::size_t key_word_index = 0;
        const auto iterations = 3 * std::max(key_words.size(), subkeys.size());
        for (std::size_t step = 0; step < iterations; ++step) {
            a = std::rotl(subkeys[subkey_index] + a + b, 3);
            subkeys[subkey_index] = a;

            const auto sum = a + b;
            const auto rotation = static_cast<int>(sum & RC6Traits::ROTATION_MASK);
            b = std::rotl(key_words[key_word_index] + sum, rotation);
            key_words[key_word_index] = b;

            subkey_index = (subkey_index + 1) % subkeys.size();
            key_word_index = (key_word_index + 1) % key_words.size();
        }

        std::vector<std::vector<std::uint8_t>> round_keys(subkeys.size(), std::vector<std::uint8_t>(word_bytes));
        for (std::size_t i = 0; i < subkeys.size(); ++i) {
            StoreLittleEndian(subkeys[i], round_keys[i]);
        }

        return round_keys;
    }

    auto RC6Algorithm::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        auto block = LoadLittleEndianWords<RC6Traits::Word, RC6Traits::BLOCK_WORDS>(input);
        auto &[a, b, c, d] = block;
        b += round_keys_[0];
        d += round_keys_[1];

        for (std::size_t round = 1; round <= RC6Traits::ROUNDS; ++round) {
            const auto t = std::rotl(b * (2u * b + 1u), RC6Traits::LOG_WORD_BITS);
            const auto u = std::rotl(d * (2u * d + 1u), RC6Traits::LOG_WORD_BITS);
            const auto t_shift = static_cast<int>(t & RC6Traits::ROTATION_MASK);
            const auto u_shift = static_cast<int>(u & RC6Traits::ROTATION_MASK);

            a = std::rotl(a ^ t, u_shift) + round_keys_[2 * round];
            c = std::rotl(c ^ u, t_shift) + round_keys_[2 * round + 1];
            block = { b, c, d, a };
        }

        a += round_keys_[RC6Traits::OUTPUT_SUBKEY_OFFSET];
        c += round_keys_[RC6Traits::OUTPUT_SUBKEY_OFFSET + 1];
        StoreLittleEndianWords(block, output);
    }

    auto RC6Algorithm::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        auto block = LoadLittleEndianWords<RC6Traits::Word, RC6Traits::BLOCK_WORDS>(input);
        auto &[a, b, c, d] = block;
        c -= round_keys_[RC6Traits::OUTPUT_SUBKEY_OFFSET + 1];
        a -= round_keys_[RC6Traits::OUTPUT_SUBKEY_OFFSET];

        for (std::size_t round = RC6Traits::ROUNDS; round > 0; --round) {
            block = { d, a, b, c };
            const auto t = std::rotl(b * (2u * b + 1u), RC6Traits::LOG_WORD_BITS);
            const auto u = std::rotl(d * (2u * d + 1u), RC6Traits::LOG_WORD_BITS);
            const auto t_shift = static_cast<int>(t & RC6Traits::ROTATION_MASK);
            const auto u_shift = static_cast<int>(u & RC6Traits::ROTATION_MASK);

            c = std::rotr(c - round_keys_[2 * round + 1], t_shift) ^ u;
            a = std::rotr(a - round_keys_[2 * round], u_shift) ^ t;
        }

        d -= round_keys_[1];
        b -= round_keys_[0];

        StoreLittleEndianWords(block, output);
    }

    auto RC6Algorithm::SetEncryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        SetKey(key);
    }

    auto RC6Algorithm::SetDecryptionKey(
        std::span<const std::uint8_t> key
    ) -> void {
        SetKey(key);
    }

    auto RC6Algorithm::SetKey(
        std::span<const std::uint8_t> key
    ) -> void {
        const auto subkeys = RC6KeyExpander{}.ExpandKey(key);

        round_keys_.resize(subkeys.size());
        for (std::size_t i = 0; i < subkeys.size(); ++i) {
            round_keys_[i] = LoadLittleEndian<RC6Traits::Word>(subkeys[i]);
        }
    }

    auto RC6Algorithm::BlockSize() const -> std::size_t {
        return RC6Traits::BLOCK_BYTES;
    }

} // namespace krypton::core
