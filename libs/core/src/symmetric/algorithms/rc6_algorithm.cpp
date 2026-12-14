#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>

#include <krypton/core/bytes.h>

#include <algorithm>
#include <bit>
#include <stdexcept>


namespace krypton::core {

    namespace {

        template <std::size_t WordBits = 32, std::size_t Rounds = 20, std::size_t MaxKeyBytes = 255>
        struct RC6AlgorithmTraits {
            static_assert(WordBits == 32);
            static_assert(MaxKeyBytes <= 255);

            using Word = std::uint32_t;

            static constexpr std::size_t WORD_BYTES = sizeof(Word);
            static constexpr std::size_t BLOCK_BYTES = 4 * WORD_BYTES;

            static constexpr int LOG_WORD_BITS = 5;
            static constexpr Word ROTATION_MASK = WordBits - 1;

            static constexpr std::size_t ROUNDS = Rounds;
            static constexpr std::size_t SUBKEY_COUNT = 2 * ROUNDS + 4;
            static constexpr std::size_t MAX_KEY_BYTES = MaxKeyBytes;
            static constexpr Word P = 0xB7E15163;
            static constexpr Word Q = 0x9E3779B9;
        };

        using Traits = RC6AlgorithmTraits<>;
        using Word = Traits::Word;

        auto ExpandKeyWords(
            std::span<const std::uint8_t> base_key
        ) -> std::vector<Word> {
            if (base_key.size() > Traits::MAX_KEY_BYTES) {
                throw std::invalid_argument("RC6 key exceeds the configured length!");
            }

            const auto key_word_count = std::max<std::size_t>(
                1, (base_key.size() + Traits::WORD_BYTES - 1) / Traits::WORD_BYTES);

            std::vector<Word> L(key_word_count);
            for (std::size_t i = 0; i < base_key.size(); ++i) {
                const auto shift = 8 * (i % Traits::WORD_BYTES);

                L[i / Traits::WORD_BYTES] |= static_cast<Word>(base_key[i]) << shift;
            }

            std::vector<Word> S(Traits::SUBKEY_COUNT);
            S[0] = Traits::P;
            for (std::size_t i = 1; i < S.size(); ++i) {
                S[i] = S[i - 1] + Traits::Q;
            }

            Word a = 0, b = 0;
            std::size_t i = 0, j = 0;

            const auto v = 3 * std::max(L.size(), S.size());
            for (std::size_t s = 0; s < v; ++s) {
                a = std::rotl(S[i] + a + b, 3);

                S[i] = a;

                const auto sum = a + b;
                const auto rotation = static_cast<int>(sum & Traits::ROTATION_MASK);
                b = std::rotl(L[j] + sum, rotation);
                L[j] = b;

                i = (i + 1) % S.size();
                j = (j + 1) % L.size();
            }

            return S;
        }

    } // namespace

    auto RC6KeyExpander::ExpandKey(
        std::span<const std::uint8_t> base_key
    ) const -> std::vector<std::vector<std::uint8_t>> {
        const auto subkeys = ExpandKeyWords(base_key);

        std::vector<std::vector<std::uint8_t>> round_keys(
            subkeys.size(), std::vector<std::uint8_t>(Traits::WORD_BYTES)
        );

        for (std::size_t i = 0; i < subkeys.size(); ++i) {
            StoreLittleEndian(subkeys[i], round_keys[i]);
        }

        return round_keys;
    }

    auto RC6Algorithm::EncryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        if (input.size() != Traits::BLOCK_BYTES ||
            output.size() != Traits::BLOCK_BYTES ||
            round_keys_.empty()) {
            throw std::invalid_argument("Invalid RC6 block or missing key!");
        }

        auto block = LoadLittleEndian<Word, 4>(input);
        auto &[a, b, c, d] = block;

        b += round_keys_[0];
        d += round_keys_[1];

        for (std::size_t i = 1; i <= Traits::ROUNDS; ++i) {
            const auto t = std::rotl(b * (2u * b + 1u), Traits::LOG_WORD_BITS);
            const auto u = std::rotl(d * (2u * d + 1u), Traits::LOG_WORD_BITS);

            const auto t_shift = static_cast<int>(t & Traits::ROTATION_MASK);
            const auto u_shift = static_cast<int>(u & Traits::ROTATION_MASK);

            a = std::rotl(a ^ t, u_shift) + round_keys_[2 * i];
            c = std::rotl(c ^ u, t_shift) + round_keys_[2 * i + 1];

            block = { b, c, d, a };
        }

        a += round_keys_[2 * Traits::ROUNDS + 2];
        c += round_keys_[2 * Traits::ROUNDS + 3];

        StoreLittleEndian(block, output);
    }

    auto RC6Algorithm::DecryptBlock(
        std::span<const std::uint8_t> input,
        std::span<std::uint8_t> output
    ) const -> void {
        if (input.size() != Traits::BLOCK_BYTES ||
            output.size() != Traits::BLOCK_BYTES ||
            round_keys_.empty()) {
            throw std::invalid_argument("Invalid RC6 block or missing key!");
        }

        auto block = LoadLittleEndian<Word, 4>(input);
        auto &[a, b, c, d] = block;

        c -= round_keys_[2 * Traits::ROUNDS + 3];
        a -= round_keys_[2 * Traits::ROUNDS + 2];

        for (std::size_t i = Traits::ROUNDS; i > 0; --i) {
            block = { d, a, b, c };

            const auto u = std::rotl(d * (2u * d + 1u), Traits::LOG_WORD_BITS);
            const auto t = std::rotl(b * (2u * b + 1u), Traits::LOG_WORD_BITS);

            const auto u_shift = static_cast<int>(u & Traits::ROTATION_MASK);
            const auto t_shift = static_cast<int>(t & Traits::ROTATION_MASK);

            c = std::rotr(c - round_keys_[2 * i + 1], t_shift) ^ u;
            a = std::rotr(a - round_keys_[2 * i], u_shift) ^ t;
        }

        d -= round_keys_[1];
        b -= round_keys_[0];

        StoreLittleEndian(block, output);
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
        round_keys_ = ExpandKeyWords(key);
    }

    auto RC6Algorithm::BlockSize() const -> std::size_t {
        return Traits::BLOCK_BYTES;
    }

} // namespace krypton::core
