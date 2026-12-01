#ifndef KRYPTON_RC6_ALGORITHM_H
#define KRYPTON_RC6_ALGORITHM_H

#include <krypton/core/block_cipher.h>

#include <array>
#include <optional>


namespace krypton::core {

    class RC6Algorithm : public ISymmetricBlockCipher {
    public:
        auto EncryptBlock(
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output
        ) const -> void override;

        auto DecryptBlock(
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output
        ) const -> void override;

        auto SetEncryptionKey(
            std::span<const std::uint8_t> key
        ) -> void override;

        auto SetDecryptionKey(
            std::span<const std::uint8_t> key
        ) -> void override;

        auto BlockSize() const -> std::size_t override;

    private:
        auto ValidateBlock(
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output
        ) const -> void;

    private:
        static constexpr std::size_t ROUNDS = 20;
        using RoundKeys = std::array<std::uint32_t, 2 * ROUNDS + 4>;

        std::optional<RoundKeys> round_keys_;
    };

} // namespace krypton::core

#endif //KRYPTON_RC6_ALGORITHM_H
