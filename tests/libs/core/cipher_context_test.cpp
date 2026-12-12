#include <krypton/core/symmetric/cipher_factory.h>

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>


namespace krypton::core {

    TEST(SymmetricCipherContextTest, KeepsModeStateAcrossProgressUpdates) {
        const std::array<std::uint8_t, 16> key{};
        const std::vector<std::uint8_t> iv(16, 1);
        auto context = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::CBC, PaddingMode::PKCS7}, key, iv);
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
        auto cipher = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::PKCS7}, key, {});
        std::stop_source stop;
        EXPECT_THROW(cipher.Encrypt({1, 2}, [&](double) { stop.request_stop(); }, stop.get_token()), std::runtime_error);
    }

} // namespace krypton::core
