//
// Created by eldar on 21.11.2026.
//

#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <vector>


namespace krypton::core {
    namespace {
        using Block = std::array<std::uint8_t, 16>;
    } // namespace

    TEST(RC6AlgorithmTest, MatchesSpecificationVectors) {
        constexpr std::array<std::uint8_t, 32> zero_key{};
        constexpr std::array<std::uint8_t, 32> key{
            0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
            0x01, 0x12, 0x23, 0x34, 0x45, 0x56, 0x67, 0x78,
            0x89, 0x9A, 0xAB, 0xBC, 0xCD, 0xDE, 0xEF, 0xF0,
            0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE
        };
        constexpr Block zero_block{};
        constexpr Block plaintext{
            0x02, 0x13, 0x24, 0x35, 0x46, 0x57, 0x68, 0x79,
            0x8A, 0x9B, 0xAC, 0xBD, 0xCE, 0xDF, 0xE0, 0xF1
        };
        struct Vector {
            std::span<const std::uint8_t> key;
            Block plaintext;
            Block ciphertext;
        };
        const std::array<Vector, 6> vectors{{
            {std::span(zero_key).first<16>(), zero_block,
                {0x8F, 0xC3, 0xA5, 0x36, 0x56, 0xB1, 0xF7, 0x78, 0xC1, 0x29, 0xDF, 0x4E, 0x98, 0x48, 0xA4, 0x1E}},
            {std::span(key).first<16>(), plaintext,
                {0x52, 0x4E, 0x19, 0x2F, 0x47, 0x15, 0xC6, 0x23, 0x1F, 0x51, 0xF6, 0x36, 0x7E, 0xA4, 0x3F, 0x18}},
            {std::span(zero_key).first<24>(), zero_block,
                {0x6C, 0xD6, 0x1B, 0xCB, 0x19, 0x0B, 0x30, 0x38, 0x4E, 0x8A, 0x3F, 0x16, 0x86, 0x90, 0xAE, 0x82}},
            {std::span(key).first<24>(), plaintext,
                {0x68, 0x83, 0x29, 0xD0, 0x19, 0xE5, 0x05, 0x04, 0x1E, 0x52, 0xE9, 0x2A, 0xF9, 0x52, 0x91, 0xD4}},
            {zero_key, zero_block,
                {0x8F, 0x5F, 0xBD, 0x05, 0x10, 0xD1, 0x5F, 0xA8, 0x93, 0xFA, 0x3F, 0xDA, 0x6E, 0x85, 0x7E, 0xC2}},
            {key, plaintext,
                {0xC8, 0x24, 0x18, 0x16, 0xF0, 0xD7, 0xE4, 0x89, 0x20, 0xAD, 0x16, 0xA1, 0x67, 0x4E, 0x5D, 0x48}}
        }};

        RC6Algorithm algorithm;
        ISymmetricBlockCipher &cipher = algorithm;
        ASSERT_EQ(cipher.BlockSize(), Block{}.size());

        for (std::size_t i = 0; i < vectors.size(); ++i) {
            SCOPED_TRACE(i);
            const auto &[vector_key, vector_plaintext, vector_ciphertext] = vectors[i];
            auto output = vector_plaintext;
            cipher.SetEncryptionKey(vector_key);
            cipher.EncryptBlock(output, output);
            EXPECT_EQ(output, vector_ciphertext);

            cipher.SetDecryptionKey(vector_key);
            cipher.DecryptBlock(vector_ciphertext, output);
            EXPECT_EQ(output, vector_plaintext);
        }
    }

    TEST(RC6AlgorithmTest, ExpandsKeyIntoLittleEndianSubkeys) {
        const RC6KeyExpander key_expander;
        const IKeyExpander &expander = key_expander;
        const std::array<std::uint8_t, 16> key{};

        const auto subkeys = expander.ExpandKey(key);
        ASSERT_EQ(subkeys.size(), 44u);
        EXPECT_EQ(subkeys.front(), (std::vector<std::uint8_t>{0x1C, 0x31, 0x66, 0x2A}));
        EXPECT_EQ(subkeys.back(), (std::vector<std::uint8_t>{0x83, 0xAC, 0x38, 0x4B}));
    }

    TEST(RC6AlgorithmTest, HandlesEmptyPartialAndMaximumLengthKeys) {
        constexpr Block plaintext{};
        constexpr std::array<std::uint8_t, 3> partial_key{ 1, 2, 3 };
        std::array<std::uint8_t, 255> max_key{};
        for (std::size_t i = 0; i < max_key.size(); ++i) {
            max_key[i] = static_cast<std::uint8_t>(i + 1);
        }

        const std::array<std::span<const std::uint8_t>, 3> keys{{ {}, partial_key, max_key }};
        constexpr std::array<Block, 3> ciphertexts{{
            {0xBC, 0x0A, 0xA9, 0x0D, 0xCC, 0x98, 0xEF, 0x69, 0x96, 0x76, 0xE3, 0xE6, 0x46, 0xA8, 0xCE, 0x0E},
            {0x30, 0x74, 0xC9, 0x06, 0xC8, 0x50, 0x7B, 0xF1, 0xA7, 0xE8, 0xE4, 0x4C, 0x74, 0x4E, 0xBB, 0x88},
            {0xF4, 0x6F, 0x45, 0x19, 0x0D, 0xC0, 0x84, 0xB3, 0x6F, 0x88, 0x29, 0x6C, 0xAB, 0x17, 0xF3, 0x0E}
        }};

        RC6Algorithm cipher;
        for (std::size_t i = 0; i < keys.size(); ++i) {
            SCOPED_TRACE(keys[i].size());
            Block output{};
            cipher.SetEncryptionKey(keys[i]);
            cipher.EncryptBlock(plaintext, output);
            EXPECT_EQ(output, ciphertexts[i]);
            cipher.DecryptBlock(ciphertexts[i], output);
            EXPECT_EQ(output, plaintext);
        }
    }

    TEST(RC6AlgorithmTest, RejectsInvalidKeySize) {
        RC6Algorithm cipher;
        const std::array<std::uint8_t, 256> key{};
        EXPECT_THROW(cipher.SetEncryptionKey(key), std::invalid_argument);
        EXPECT_THROW(cipher.SetDecryptionKey(key), std::invalid_argument);
    }
} // namespace krypton::core
