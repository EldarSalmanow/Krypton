#include <krypton/core/protocols/payload_codec.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <stdexcept>

namespace krypton::core {

    TEST(PayloadCodecTest, KeepsBinaryTailWithZeroPadding) {
        const std::array<std::uint8_t, 16> key{};
        const std::array<std::uint8_t, 4> data{0x80, 0xff, 0, 0};
        auto cipher = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::Zeros}, key, {});
        const auto decoded = cipher.Decrypt(cipher.Encrypt(EncodePayload({"image.png", data})));
        const auto payload = DecodePayload(decoded);
        EXPECT_EQ(payload.name, "image.png");
        EXPECT_TRUE(std::ranges::equal(payload.data, data));
    }

    TEST(PayloadCodecTest, RejectsTruncatedData) {
        const std::array<std::uint8_t, 2> data{1, 2};
        auto bytes = EncodePayload({"file", data});
        bytes.pop_back();
        EXPECT_THROW(DecodePayload(bytes), std::invalid_argument);
    }

    TEST(PayloadCodecTest, StopsCipherAfterProgressCallback) {
        const std::array<std::uint8_t, 16> key{};
        auto cipher = CipherFactory::Create({CipherAlgorithm::RC6, CipherMode::ECB, PaddingMode::PKCS7}, key, {});
        std::stop_source stop;
        EXPECT_THROW(cipher.Encrypt({1, 2}, [&](double) { stop.request_stop(); }, stop.get_token()), std::runtime_error);
    }
}
