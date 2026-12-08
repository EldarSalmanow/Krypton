#ifndef KRYPTON_KEY_DERIVATION_H
#define KRYPTON_KEY_DERIVATION_H

#include <cstdint>
#include <span>
#include <vector>


namespace krypton::core {

    auto WipeKey(std::span<std::uint8_t> key) -> void;

    class IKeyDerivationFunction {
    public:
        virtual ~IKeyDerivationFunction() = default;

    public:
        virtual auto DeriveKey(
            std::span<const std::uint8_t> input_key,
            std::uint64_t output_key_size_bytes,
            std::span<const std::uint8_t> salt = {},
            std::span<const std::uint8_t> info = {}
        ) const -> std::vector<std::uint8_t> = 0;
    };

    class TruncationKDF : public IKeyDerivationFunction {
    public:
        auto DeriveKey(
            std::span<const std::uint8_t> input_key,
            std::uint64_t output_key_size_bytes,
            std::span<const std::uint8_t> salt = {},
            std::span<const std::uint8_t> info = {}
        ) const -> std::vector<std::uint8_t> override;
    };

} // namespace krypton::core

#endif //KRYPTON_KEY_DERIVATION_H
