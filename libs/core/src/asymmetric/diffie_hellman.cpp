#include <krypton/core/asymmetric/diffie_hellman.h>

#include <krypton/core/digest/key_derivation.h>
#include <krypton/core/math/primitive_root.h>

#include <krypton/core/private/sodium_init.h>

#include <sodium/crypto_hash_sha512.h>
#include <sodium/utils.h>

#include <algorithm>
#include <array>
#include <stdexcept>


namespace krypton::core {

    DiffieHellmanService::ParameterGenerator::ParameterGenerator(
        primality::PrimalityTestType test_type,
        double min_probability,
        std::size_t bit_length
    ) : test_type_(test_type),
        min_probability_(min_probability),
        bit_length_(bit_length) {}

    auto DiffieHellmanService::ParameterGenerator::GenerateParameters() const -> DHParameters {
        if (bit_length_ < 3) {
            throw std::invalid_argument("Diffie-Hellman parameters must have at least three bits");
        }

        const auto primality_test = primality::PrimalityTestFactory::CreatePrimalityTest(test_type_);

        BigInt q, p;
        do {
            q = math::GenerateRandomOddWithBitLength(bit_length_ - 1);

            p = 2 * q + 1;
        } while (!primality_test->IsPrime(q, min_probability_) ||
                 !primality_test->IsPrime(p, min_probability_));

        const math::PrimitiveRootService primitive_roots_service;

        const std::array<BigInt, 2> factors{2, q};

        const auto g = primitive_roots_service.FindFirstPrimitiveRoot(p, p - 1, factors);

        return DHParameters {
            .p = p,
            .g = g.value()
        };
    }

    DiffieHellmanService::DiffieHellmanService(
        primality::PrimalityTestType test_type,
        double min_probability,
        std::size_t bit_length
    ) : parameter_generator_(test_type, min_probability, bit_length) {}

    auto DiffieHellmanService::ChatParameters() -> const DHParameters & {
        // RFC 3526, MODP group 14.
        static const DHParameters parameters{
            BigInt("0xFFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD1"
                   "29024E088A67CC74020BBEA63B139B22514A08798E3404DD"
                   "EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245"
                   "E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
                   "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3D"
                   "C2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F"
                   "83655D23DCA3AD961C62F356208552BB9ED529077096966D"
                   "670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
                   "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9"
                   "DE2BCBF6955817183995497CEA956AE515D2261898FA0510"
                   "15728E5A8AACAA68FFFFFFFFFFFFFFFF"),
            2
        };
        return parameters;
    }

    auto DiffieHellmanService::EncodePublicKey(
        const BigInt &key
    ) -> std::string {
        const auto bytes = math::EncodeBigEndian(key, DH_PUBLIC_KEY_BYTES);
        return {reinterpret_cast<const char *>(bytes.data()), bytes.size()};
    }

    auto DiffieHellmanService::DecodePublicKey(
        std::string_view bytes
    ) -> BigInt {
        if (bytes.size() != DH_PUBLIC_KEY_BYTES) {
            throw std::invalid_argument("Invalid Diffie-Hellman public key size");
        }
        return math::DecodeBigEndian({reinterpret_cast<const std::uint8_t *>(bytes.data()), bytes.size()});
    }

    auto DiffieHellmanService::IsValidPublicKey(
        const DHParameters &parameters,
        const BigInt &public_key
    ) -> bool {
        return public_key > 1 && public_key < parameters.p - 1 &&
               (math::JacobiSymbol(parameters.g, parameters.p) != 1 ||
                math::JacobiSymbol(public_key, parameters.p) == 1);
    }

    auto DiffieHellmanService::GenerateKeyPair(const DHParameters &parameters) const -> DHKeyPair {
        const BigInt &p = parameters.p, &g = parameters.g;
        if (p < 5 || math::IsEven(p) || g <= 1 || g >= p - 1) {
            throw std::invalid_argument("Invalid Diffie-Hellman parameters");
        }

        const auto upper = std::min(BigInt(p - 2), BigInt((BigInt(1) << 256) - 1));
        BigInt x;
        do {
            x = math::GenerateRandomInRange(2, upper);
        } while (x == (p - 1) / 2);

        return DHKeyPair {
            .private_key = x,
            .public_key = math::PowMod(g, x, p)
        };
    }

    auto DiffieHellmanService::ComputeSharedSecret(
        const DHParameters &parameters,
        const BigInt &private_key,
        const BigInt &peer_public_key
    ) const -> BigInt {
        if (!IsValidPublicKey(parameters, peer_public_key)) {
            throw std::invalid_argument("Invalid Diffie-Hellman public key");
        }
        if (private_key < 2 || private_key >= parameters.p - 1) {
            throw std::invalid_argument("Invalid Diffie-Hellman private key");
        }
        return math::PowMod(peer_public_key, private_key, parameters.p);
    }

    auto DiffieHellmanService::DeriveSessionKey(
        const DHKeyPair &own,
        const BigInt &peer_public_key,
        std::string_view chat_id
    ) const -> std::vector<std::uint8_t> {
        detail::InitSodium();
        auto secret = math::EncodeBigEndian(
            ComputeSharedSecret(ChatParameters(), own.private_key, peer_public_key), DH_PUBLIC_KEY_BYTES
        );
        const auto [first, second] = std::minmax(own.public_key, peer_public_key);
        const auto first_key = math::EncodeBigEndian(first, DH_PUBLIC_KEY_BYTES);
        const auto second_key = math::EncodeBigEndian(second, DH_PUBLIC_KEY_BYTES);
        constexpr std::string_view domain = "Krypton chat key v1";

        crypto_hash_sha512_state hash;
        crypto_hash_sha512_init(&hash);
        crypto_hash_sha512_update(&hash, reinterpret_cast<const std::uint8_t *>(domain.data()), domain.size());
        crypto_hash_sha512_update(&hash, secret.data(), secret.size());
        crypto_hash_sha512_update(&hash, first_key.data(), first_key.size());
        crypto_hash_sha512_update(&hash, second_key.data(), second_key.size());
        crypto_hash_sha512_update(&hash, reinterpret_cast<const std::uint8_t *>(chat_id.data()), chat_id.size());
        std::array<std::uint8_t, crypto_hash_sha512_BYTES> digest{};
        crypto_hash_sha512_final(&hash, digest.data());
        sodium_memzero(secret.data(), secret.size());
        auto key = TruncationKDF{}.DeriveKey(digest, 32);
        sodium_memzero(digest.data(), digest.size());
        return key;
    }

    auto DiffieHellmanService::GetParameterGenerator() const -> const ParameterGenerator & {
        return parameter_generator_;
    }
}
