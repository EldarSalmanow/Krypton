#include <krypton/core/digest/hash.h>

#include <gtest/gtest.h>


namespace krypton::core {

    TEST(Argon2HasherTest, VerifiesOnlyTheOriginalPassword) {
        const Argon2Hasher hasher;
        const std::string password = "krypton-password";
        const auto hash = hasher.Hash(password);

        EXPECT_TRUE(hash.starts_with("$argon2id$"));
        EXPECT_TRUE(hasher.Verify(password, hash));
        EXPECT_FALSE(hasher.Verify("wrong-password", hash));
        EXPECT_FALSE(hasher.Verify(password, hash.substr(0, hash.size() - 1)));
    }

    TEST(Argon2HasherTest, GeneratesASeparateSaltForEachHash) {
        const Argon2Hasher hasher;

        EXPECT_NE(hasher.Hash("same-password"), hasher.Hash("same-password"));
    }

    TEST(HashTest, ComputesSha256) {
        EXPECT_EQ(Sha256Hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    }

    TEST(RandomTest, GeneratesHexTokens) {
        const auto token = GenerateToken();

        EXPECT_EQ(token.size(), 64);
        EXPECT_EQ(token.find_first_not_of("0123456789abcdef"), std::string::npos);
        EXPECT_NE(token, GenerateToken());
    }

} // namespace krypton::core
