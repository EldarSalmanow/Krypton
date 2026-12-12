#include <krypton/core/asymmetric/diffie_hellman.h>

#include <krypton/core/math/primitive_root.h>

#include <algorithm>
#include <array>
#include <stdexcept>


namespace krypton::core {

    auto DiffieHellmanService::GenerateParameters(
        primality::PrimalityTestType test_type,
        double min_probability,
        std::size_t bit_length
    ) -> DHParameters {
        if (bit_length < 3) {
            throw std::invalid_argument("Diffie-Hellman parameters must have at least three bits");
        }

        const auto primality_test = primality::PrimalityTestFactory::CreatePrimalityTest(test_type);

        BigInt q, p;
        do {
            q = math::GenerateRandomOddWithBitLength(bit_length - 1);
            p = 2 * q + 1;
        } while (!primality_test->IsPrime(q, min_probability) ||
                 !primality_test->IsPrime(p, min_probability));

        const std::array<BigInt, 2> factors{2, q};
        const auto g = math::PrimitiveRootService{}.FindFirstPrimitiveRoot(p, p - 1, factors);

        return {p, g.value()};
    }

    auto DiffieHellmanService::GenerateKeyPair(
        const DHParameters &parameters,
        std::size_t private_key_bits
    ) -> DHKeyPair {
        const auto &[p, g] = parameters;
        if (p < 5 || math::IsEven(p) || g <= 1 || g >= p - 1 || private_key_bits < 2) {
            throw std::invalid_argument("Invalid Diffie-Hellman parameters");
        }

        const auto bits = std::min<std::size_t>(private_key_bits, boost::multiprecision::msb(p) + 1);
        const auto upper = std::min(BigInt(p - 2), BigInt((BigInt(1) << bits) - 1));
        BigInt private_key;
        do {
            private_key = math::GenerateRandomInRange(2, upper);
        } while (private_key == (p - 1) / 2);

        return {private_key, math::PowMod(g, private_key, p)};
    }

    auto DiffieHellmanService::ComputeSharedSecret(
        const DHParameters &parameters,
        const BigInt &private_key,
        const BigInt &peer_public_key
    ) -> BigInt {
        const auto &[p, g] = parameters;
        if (peer_public_key <= 1 || peer_public_key >= p - 1 ||
            (math::JacobiSymbol(g, p) == 1 && math::JacobiSymbol(peer_public_key, p) != 1)) {
            throw std::invalid_argument("Invalid Diffie-Hellman public key");
        }
        if (private_key < 2 || private_key >= p - 1) {
            throw std::invalid_argument("Invalid Diffie-Hellman private key");
        }
        return math::PowMod(peer_public_key, private_key, p);
    }

} // namespace krypton::core
