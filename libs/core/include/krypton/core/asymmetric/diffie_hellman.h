#ifndef KRYPTON_CORE_DIFFIE_HELLMAN_H
#define KRYPTON_CORE_DIFFIE_HELLMAN_H

#include <krypton/core/math/primality_test.h>

namespace krypton::core {

    struct DHParameters {
        BigInt p;
        BigInt g;
    };

    struct DHKeyPair {
        BigInt private_key;
        BigInt public_key;
    };

    // TODO: make statefull DH service?
    class DiffieHellmanService {
    public:
        static auto GenerateParameters(
            primality::PrimalityTestType test_type,
            double min_probability,
            std::size_t bit_length
        ) -> DHParameters;

        static auto GenerateKeyPair(
            const DHParameters &parameters,
            std::size_t private_key_bits
        ) -> DHKeyPair;

        static auto ComputeSharedSecret(
            const DHParameters &parameters,
            const BigInt &private_key,
            const BigInt &peer_public_key
        ) -> BigInt;
    };

} // namespace krypton::core

#endif //KRYPTON_CORE_DIFFIE_HELLMAN_H
