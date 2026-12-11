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

} // namespace krypton::core
