#include <krypton/core/asymmetric/diffie_hellman.h>
#include <krypton/core/bytes.h>
#include <krypton/core/math/primitive_root.h>
#include <krypton/core/digest/key_derivation.h>
#include <krypton/api/cipher.h>

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>


namespace krypton::core {

    TEST(BytesTest, ClearsOnlyTheRequestedBytes) {
        std::array<std::uint8_t, 4> bytes{1, 2, 3, 4};
        SecureZeroBytes(std::span(bytes).subspan(1, 2));
        EXPECT_EQ(bytes, (std::array<std::uint8_t, 4>{1, 0, 0, 4}));
    }

    TEST(BytesTest, ReadsBigEndianAndWrapsCounter) {
        std::array<std::uint8_t, 2> counter{0xff, 0xfe};
        EXPECT_EQ(LoadBigEndian<std::uint16_t>(counter), 0xfffe);
        AddToCounter(counter, 2);
        EXPECT_EQ(LoadBigEndian<std::uint16_t>(counter), 0);
        EXPECT_THROW(LoadBigEndian<std::uint32_t>(counter), std::invalid_argument);
    }

    TEST(PrimitiveRootTest, CountsRootsForPrimeAndCompositeModuli) {
        const math::PrimitiveRootService roots;
        EXPECT_EQ(roots.CountPrimitiveRoots(23), BigInt(10));
        EXPECT_EQ(roots.CountPrimitiveRoots(18), BigInt(2));
        EXPECT_EQ(roots.CountPrimitiveRoots(8), BigInt(0));
    }

    TEST(PrimalityTest, UsesValidBasesForEachAlgorithm) {
        using primality::PrimalityTestType;
        for (auto type : {PrimalityTestType::Fermat, PrimalityTestType::SolovayStrassen, PrimalityTestType::MillerRabin}) {
            const auto test = primality::PrimalityTestFactory::CreatePrimalityTest(type);
            EXPECT_TRUE(test->IsPrime(23, 0.999));
            EXPECT_FALSE(test->IsPrime(9, 0.999));
        }
    }

    TEST(DiffieHellmanTest, MatchesSmallReferenceVector) {
        const DiffieHellmanService dh({23, 5});

        EXPECT_EQ(dh.ComputeSharedSecret(6, 19), BigInt(2));
        EXPECT_EQ(dh.ComputeSharedSecret(15, 8), BigInt(2));
    }

    TEST(DiffieHellmanTest, ComputesSameSecretForBothParticipants) {
        const DiffieHellmanService dh({BigInt(api::CHAT_DH_PRIME), api::CHAT_DH_GENERATOR});
        const auto alice = dh.GenerateKeyPair();
        const auto bob = dh.GenerateKeyPair();

        EXPECT_LT(alice.private_key, BigInt(1) << 256);
        EXPECT_EQ(dh.ComputeSharedSecret(alice.private_key, bob.public_key),
                  dh.ComputeSharedSecret(bob.private_key, alice.public_key));
    }

    TEST(DiffieHellmanTest, RejectsTrivialAndInvalidSubgroupKeys) {
        const DiffieHellmanService dh({23, 2});

        EXPECT_TRUE(dh.IsValidPublicKey(8));
        for (const int key : {0, 1, 21, 22}) {
            EXPECT_FALSE(dh.IsValidPublicKey(key));
            EXPECT_THROW(dh.ComputeSharedSecret(6, key), std::invalid_argument);
        }
        EXPECT_THROW(dh.ComputeSharedSecret(11, 8), std::invalid_argument);
        EXPECT_THROW(dh.GenerateKeyPair(1), std::invalid_argument);
    }

    TEST(DiffieHellmanTest, GeneratesSafePrimeAndGenerator) {
        const auto parameters = DiffieHellmanService::GenerateParameters(primality::PrimalityTestType::MillerRabin, 0.999999, 12);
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
