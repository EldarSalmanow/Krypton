#ifndef KRYPTON_DIFFIE_HELLMAN_H
#define KRYPTON_DIFFIE_HELLMAN_H

#include <krypton/core/math/primality_test.h>

#include <string>
#include <string_view>

namespace krypton::core {

    constexpr std::size_t DH_PUBLIC_KEY_BYTES = 256;

    struct DHParameters {
        BigInt p;
        BigInt g;
    };

    struct DHKeyPair {
        BigInt private_key;
        BigInt public_key;
    };

    class DiffieHellmanService {
    public:
        class ParameterGenerator {
        public:
            ParameterGenerator(
                primality::PrimalityTestType test_type,
                double min_probability,
                std::size_t bit_length
            );

        public:
            auto GenerateParameters() const -> DHParameters;

        private:
            primality::PrimalityTestType test_type_;
            double min_probability_;
            std::size_t bit_length_;
        };

    public:
        DiffieHellmanService(
            primality::PrimalityTestType test_type = primality::PrimalityTestType::MillerRabin,
            double min_probability = 0.999999,
            std::size_t bit_length = DH_PUBLIC_KEY_BYTES * 8
        );

    public:
        static auto ChatParameters() -> const DHParameters &;
        static auto EncodePublicKey(const BigInt &key) -> std::string;
        static auto DecodePublicKey(std::string_view bytes) -> BigInt;
        static auto IsValidPublicKey(
            const DHParameters &parameters,
            const BigInt &public_key
        ) -> bool;

        auto GenerateKeyPair(
            const DHParameters &parameters
        ) const -> DHKeyPair;

        auto ComputeSharedSecret(
            const DHParameters &parameters,
            const BigInt &private_key,
            const BigInt &peer_public_key
        ) const -> BigInt;

        auto DeriveSessionKey(
            const DHKeyPair &own,
            const BigInt &peer_public_key,
            std::string_view chat_id
        ) const -> std::vector<std::uint8_t>;

    public:
        auto GetParameterGenerator() const -> const ParameterGenerator &;

    private:
        ParameterGenerator parameter_generator_;
    };

} // namespace krypton::core

#endif //KRYPTON_DIFFIE_HELLMAN_H
