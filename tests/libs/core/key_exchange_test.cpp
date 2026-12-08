#include <krypton/core/asymmetric/diffie_hellman.h>
#include <krypton/core/digest/key_derivation.h>

#include <gtest/gtest.h>

#include <array>


namespace krypton::core {

    TEST(DiffieHellmanTest, MatchesSmallReferenceVector) {
        const DiffieHellmanService service;
        const DHParameters parameters{23, 5};

        EXPECT_EQ(service.ComputeSharedSecret(parameters, 6, 19), BigInt(2));
        EXPECT_EQ(service.ComputeSharedSecret(parameters, 15, 8), BigInt(2));
    }

    TEST(DiffieHellmanTest, DerivesSameKeyForBothChatParticipants) {
        const DiffieHellmanService service;
        const auto &parameters = service.ChatParameters();
        const auto alice = service.GenerateKeyPair(parameters);
        const auto bob = service.GenerateKeyPair(parameters);
        const auto encoded = service.EncodePublicKey(bob.public_key);

        EXPECT_EQ(encoded.size(), DH_PUBLIC_KEY_BYTES);
        EXPECT_EQ(service.DecodePublicKey(encoded), bob.public_key);
        EXPECT_THROW(service.DecodePublicKey(encoded.substr(1)), std::invalid_argument);

        const auto key = service.DeriveSessionKey(alice, service.DecodePublicKey(encoded), "chat-a");
        EXPECT_EQ(key.size(), 32);
        EXPECT_EQ(key, service.DeriveSessionKey(bob, alice.public_key, "chat-a"));
        EXPECT_NE(key, service.DeriveSessionKey(bob, alice.public_key, "chat-b"));
    }

    TEST(DiffieHellmanTest, RejectsTrivialAndInvalidSubgroupKeys) {
        const auto &parameters = DiffieHellmanService::ChatParameters();

        EXPECT_FALSE(DiffieHellmanService::IsValidPublicKey(parameters, 0));
        EXPECT_FALSE(DiffieHellmanService::IsValidPublicKey(parameters, 1));
        EXPECT_FALSE(DiffieHellmanService::IsValidPublicKey(parameters, parameters.p - 1));
        EXPECT_FALSE(DiffieHellmanService::IsValidPublicKey(parameters, parameters.p - 2));
    }

    TEST(DiffieHellmanTest, GeneratesSafePrimeAndGenerator) {
        const DiffieHellmanService service(primality::PrimalityTestType::MillerRabin, 0.999999, 12);
        const auto parameters = service.GetParameterGenerator().GenerateParameters();
        const BigInt order = (parameters.p - 1) / 2;

        EXPECT_EQ(boost::multiprecision::msb(parameters.p) + 1, 12);
        EXPECT_NE(math::PowMod(parameters.g, 2, parameters.p), BigInt(1));
        EXPECT_NE(math::PowMod(parameters.g, order, parameters.p), BigInt(1));
    }

    TEST(KeyDerivationTest, SupportsTruncationExpansionAndEmptyOutput) {
        const TruncationKDF kdf;
        const std::array<std::uint8_t, 2> input{10, 20};

        EXPECT_EQ(kdf.DeriveKey(input, 1), (std::vector<std::uint8_t>{10}));
        EXPECT_EQ(kdf.DeriveKey(input, 4), (std::vector<std::uint8_t>{10, 20, 8, 23}));
        EXPECT_TRUE(kdf.DeriveKey({}, 0).empty());
        EXPECT_THROW(kdf.DeriveKey({}, 1), std::invalid_argument);
    }

} // namespace krypton::core
