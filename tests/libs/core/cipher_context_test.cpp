#include <krypton/core/symmetric/algorithms/mac_guffin_algorithm.h>
#include <krypton/core/symmetric/algorithms/rc6_algorithm.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>


namespace krypton::core {

    TEST(BlockCipherTest, RejectsMissingKeysAndShortBuffers) {
        MacGuffinAlgorithm mac_guffin;
        RC6Algorithm rc6;
        const std::array<ISymmetricBlockCipher *, 2> ciphers{&mac_guffin, &rc6};
        const std::array<std::uint8_t, 16> key{};

        for (auto *cipher : ciphers) {
            std::vector<std::uint8_t> block(cipher->BlockSize());
            std::vector<std::uint8_t> small(block.size() - 1);
            EXPECT_THROW(cipher->EncryptBlock(block, block), std::invalid_argument);
            EXPECT_THROW(cipher->DecryptBlock(block, block), std::invalid_argument);

            cipher->SetEncryptionKey(key);
            EXPECT_THROW(cipher->EncryptBlock(small, block), std::invalid_argument);
            EXPECT_THROW(cipher->EncryptBlock(block, small), std::invalid_argument);
            EXPECT_THROW(cipher->DecryptBlock(small, block), std::invalid_argument);
            EXPECT_THROW(cipher->DecryptBlock(block, small), std::invalid_argument);
        }
    }

    TEST(BlockCipherTest, SetsDecryptionKeyOnAFreshCipher) {
        MacGuffinAlgorithm mac_guffin;
        RC6Algorithm rc6;
        const std::array<ISymmetricBlockCipher *, 2> ciphers{&mac_guffin, &rc6};
        const std::array<std::uint8_t, 16> key{};

        for (auto *cipher : ciphers) {
            std::vector<std::uint8_t> block(cipher->BlockSize());
            cipher->SetDecryptionKey(key);
            cipher->DecryptBlock(block, block);

            cipher->SetEncryptionKey(key);
            cipher->EncryptBlock(block, block);
            EXPECT_EQ(block, std::vector<std::uint8_t>(cipher->BlockSize()));
        }
    }

    TEST(CipherFactoryTest, UsesTheEntireRC6Key) {
        std::array<std::uint8_t, 32> key{};
        key.back() = 1;
        const std::vector<std::uint8_t> block(16);
        std::array<std::uint8_t, 16> expected{};
        RC6Algorithm rc6;
        rc6.SetEncryptionKey(key);
        rc6.EncryptBlock(block, expected);

        auto context = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::PKCS7}, key);
        const auto encrypted = context.Encrypt(block);
        ASSERT_GE(encrypted.size(), expected.size());
        EXPECT_TRUE(std::ranges::equal(std::span(encrypted).first<16>(), expected));
    }

    TEST(CipherFactoryTest, RejectsInvalidModeParameters) {
        const std::array<std::uint8_t, 16> key{};
        const std::vector<std::uint8_t> iv(16);
        CipherSettings settings{CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::PKCS7};
        EXPECT_THROW(CipherFactory::Create(settings, key, {iv}), std::invalid_argument);

        settings.mode = CipherMode::CBC;
        EXPECT_THROW(CipherFactory::Create(settings, key), std::invalid_argument);

        settings.mode = CipherMode::RandomDelta;
        EXPECT_THROW(CipherFactory::Create(settings, key, {iv}), std::invalid_argument);
        EXPECT_THROW(CipherFactory::Create(settings, key, {iv, 0}), std::invalid_argument);
        EXPECT_THROW(CipherFactory::Create(settings, key, {iv, 2}), std::invalid_argument);
    }

    TEST(SymmetricCipherContextTest, KeepsHighCounterBytesInCtrAndRandomDelta) {
        // IV and delta are both 2^64 - 1. The third block uses IV + 2 * delta.
        const std::array<std::uint8_t, 16> key{};
        const auto delta = std::numeric_limits<std::uint64_t>::max();
        std::vector<std::uint8_t> iv(16);
        std::fill(iv.begin() + 8, iv.end(), 0xff);
        RC6Algorithm rc6;
        rc6.SetEncryptionKey(key);

        for (auto mode : {CipherMode::CTR, CipherMode::RandomDelta}) {
            auto context = CipherFactory::Create({CipherAlgorithm::RC6, mode, PaddingMode::PKCS7}, key, {iv, delta});
            const auto data = context.Encrypt(std::vector<std::uint8_t>(48));

            std::vector<std::uint8_t> counter(16);
            if (mode == CipherMode::CTR) {
                counter[7] = 1;
                counter[15] = 1;
            } else {
                counter = iv;
                counter[7] = 2;
                counter[15] = 0xfd;
            }

            std::array<std::uint8_t, 16> expected{};
            rc6.EncryptBlock(counter, expected);
            ASSERT_EQ(data.size(), 48);
            EXPECT_TRUE(std::ranges::equal(std::span(data).last<16>(), expected));
        }
    }

    TEST(SymmetricCipherContextTest, KeepsModeStateAcrossProgressUpdates) {
        const std::array<std::uint8_t, 16> key{};
        const std::vector<std::uint8_t> iv(16, 1);
        auto context = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::CBC, PaddingMode::PKCS7}, key, {iv});
        const std::vector<std::uint8_t> plain_text(600 * 1024 + 3, 42);
        std::vector<double> progress;
        const auto report = [&](double value) { progress.push_back(value); };

        const auto ciphertext = context.Encrypt(plain_text, report);
        ASSERT_GT(progress.size(), 2);
        EXPECT_EQ(progress.front(), 0.0);
        EXPECT_EQ(progress.back(), 1.0);
        EXPECT_EQ(ciphertext, context.EncryptAsync(plain_text).get());
        EXPECT_EQ(context.Decrypt(ciphertext, report), plain_text);
    }

    TEST(SymmetricCipherContextTest, StopsCipherAfterProgressCallback) {
        const std::array<std::uint8_t, 16> key{};
        auto cipher = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::PKCS7}, key);
        std::stop_source stop;
        EXPECT_THROW(cipher.Encrypt({1, 2}, [&](double) { stop.request_stop(); }, stop.get_token()), std::runtime_error);
    }

} // namespace krypton::core
