//
// Created by eldar on 21.11.2026.
//

#include <krypton/core/mac_guffin_algorithm.h>

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>


namespace krypton::core {
    namespace {
        using Block = std::array<std::uint8_t, 8>;
        using Key = std::array<std::uint8_t, 16>;

        constexpr Key SEQUENTIAL_KEY{
            0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
            0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
        };
    } // namespace

    TEST(MacGuffinAlgorithmTest, MatchesReferenceVectors) {
        // Expected ciphertexts from the reference algorithm in the paper's appendix.
        constexpr std::array<Key, 2> keys{{ {}, SEQUENTIAL_KEY }};
        constexpr std::array<Block, 2> plaintexts{{
            {},
            {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07}
        }};
        constexpr std::array<Block, 2> ciphertexts{{
            {0xA5, 0x60, 0xAE, 0x03, 0x7F, 0xDC, 0x2D, 0xB4},
            {0xDD, 0xD5, 0x24, 0x72, 0x4D, 0xAB, 0x18, 0xE8}
        }};

        MacGuffinAlgorithm algorithm;
        ISymmetricBlockCipher &cipher = algorithm;
        ASSERT_EQ(cipher.BlockSize(), Block{}.size());

        for (std::size_t i = 0; i < keys.size(); ++i) {
            SCOPED_TRACE(i);
            Block output{};
            cipher.SetEncryptionKey(keys[i]);
            cipher.EncryptBlock(plaintexts[i], output);
            EXPECT_EQ(output, ciphertexts[i]);

            output = ciphertexts[i];
            cipher.SetDecryptionKey(keys[i]);
            cipher.DecryptBlock(output, output);
            EXPECT_EQ(output, plaintexts[i]);
        }
    }

    TEST(MacGuffinAlgorithmTest, ExposesRoundFunctionAndKeySchedule) {
        const MacGuffinRoundFunction round_function;
        const IRoundFunction &round = round_function;
        constexpr std::array<std::uint8_t, 6> control{ 0x00, 0x11, 0x22, 0x33, 0x44, 0x55 };
        constexpr std::array<std::uint8_t, 6> key{ 0xFE, 0xDC, 0xBA, 0x98, 0x76, 0x54 };
        constexpr std::array<std::uint8_t, 2> expected{ 0x28, 0x81 };
        std::array<std::uint8_t, 2> output{};
        round.ProcessBlock(control, key, output);
        EXPECT_EQ(output, expected);

        const MacGuffinKeyExpander key_expander;
        const IKeyExpander &expander = key_expander;
        const auto round_keys = expander.ExpandKey(SEQUENTIAL_KEY);
        ASSERT_EQ(round_keys.size(), 32u);
        EXPECT_EQ(round_keys.front(), (std::vector<std::uint8_t>{0xA0, 0x1F, 0x1E, 0xD8, 0x0E, 0x19}));
        EXPECT_EQ(round_keys.back(), (std::vector<std::uint8_t>{0x45, 0xB2, 0xEB, 0x6A, 0x18, 0xE6}));
    }

    TEST(MacGuffinAlgorithmTest, RejectsInvalidSizesAndMissingKey) {
        MacGuffinAlgorithm cipher;
        const Block input{};
        Block output{};
        EXPECT_THROW(cipher.EncryptBlock(input, output), std::runtime_error);
        EXPECT_THROW(cipher.DecryptBlock(input, output), std::runtime_error);
        EXPECT_THROW(cipher.SetEncryptionKey({}), std::invalid_argument);

        cipher.SetEncryptionKey(SEQUENTIAL_KEY);
        EXPECT_THROW(cipher.EncryptBlock(std::span(input).first<7>(), output), std::invalid_argument);
        EXPECT_THROW(cipher.DecryptBlock(input, std::span(output).first<7>()), std::invalid_argument);
    }
} // namespace krypton::core
