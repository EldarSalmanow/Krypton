#ifndef KRYPTON_MAC_GUFFIN_ALGORITHM_H
#define KRYPTON_MAC_GUFFIN_ALGORITHM_H

#include <krypton/core/symmetric/interfaces/block_cipher.h>
#include <krypton/core/symmetric/interfaces/key_expander.h>
#include <krypton/core/symmetric/interfaces/round_function.h>

#include <memory>


namespace krypton::core {

    class GeneralizedUnbalancedFeistelNetwork : public ISymmetricBlockCipher {
    public:
        static constexpr std::size_t BLOCK_BYTES = 8;
        static constexpr std::size_t TARGET_BYTES = 2;

    public:
        GeneralizedUnbalancedFeistelNetwork(
            std::unique_ptr<IKeyExpander> key_expander,
            std::unique_ptr<IRoundFunction> round_function
        );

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
        std::unique_ptr<IKeyExpander> key_expander_;
        std::unique_ptr<IRoundFunction> round_function_;
        std::vector<std::vector<std::uint8_t>> round_keys_;
    };

    class MacGuffinKeyExpander : public IKeyExpander {
    public:
        auto ExpandKey(
            std::span<const std::uint8_t> base_key
        ) const -> std::vector<std::vector<std::uint8_t>> override;
    };

    class MacGuffinRoundFunction : public IRoundFunction {
    public:
        auto ProcessBlock(
            std::span<const std::uint8_t> input_block,
            std::span<const std::uint8_t> round_key,
            std::span<std::uint8_t> output_block
        ) const -> void override;
    };

    class MacGuffinAlgorithm : public ISymmetricBlockCipher {
    public:
        MacGuffinAlgorithm();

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
        GeneralizedUnbalancedFeistelNetwork network_;
    };

} // namespace krypton::core

#endif //KRYPTON_MAC_GUFFIN_ALGORITHM_H
