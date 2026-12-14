#ifndef KRYPTON_CORE_MAC_GUFFIN_ALGORITHM_H
#define KRYPTON_CORE_MAC_GUFFIN_ALGORITHM_H

#include <krypton/core/symmetric/interfaces/block_cipher.h>
#include <krypton/core/symmetric/interfaces/key_expander.h>
#include <krypton/core/symmetric/interfaces/round_function.h>

#include <memory>


namespace krypton::core {

    /*
     *
     * MacGuffin
     *
     * Many of its characteristics are simular with DES (Feistel network).
     * Key difference with DES: using generalized unbalanced Feistel network (GUFN), where network modifies only 16 bytes
     *
     * Parameters:
     * 32 rounds
     * 128 bits key
     * 64 bits block
     *
     * GUFN:
     * left block - target
     * right block - control
     *
     * Encryption
     * 1. split input 64-bits block to 4 16-bits blocks ((1) - target, (2, 3, 4) - control)
     * 2. XOR control blocks with three words from subkey
     * 3. split control block to 8 6-bits blocks and pass it to 8 6-bits S-boxes (that each produces 2-bits of output)
     * 4. 16-bits output block are permutated and XOR with target (left) block
     * 5. switch left <-> right
     *
     * Decryption
     * Simular with encryption, but subkeys in reverse order
     *
     * RC6 - fully parametrized family of encryption algorithms.
     * RC6-w/r/b:
     * - w - word size in bits
     * - r - count of rounds
     * - b - length of encryption key in bytes
     *
     * Basic Parameters:
     * w = 32
     * r = 20
     *
     * 128 bit input/output blocks??
     *
     * Key Schedule
     * Input: key of 0 <= b <= 255 bytes
     * Output: 2r + 4 words (w bits each), stored in S[0, ..., 2r + 3]
     *
     * Encryption & Decryption
     * Input & Output: 4 w-bit registers A, B, C, D; first byte - LSB A, last byte - MSB D
     *
     *
     * Differences with RC5
     * -
     *
     */

    // MacGuffin uses one target word and three control words per round.
    class GeneralizedUnbalancedFeistelNetwork : public ISymmetricBlockCipher {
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
        auto SetKey(
            std::span<const std::uint8_t> key
        ) -> void;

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

    class MacGuffinAlgorithm : public GeneralizedUnbalancedFeistelNetwork {
    public:
        MacGuffinAlgorithm();
    };

} // namespace krypton::core

#endif //KRYPTON_CORE_MAC_GUFFIN_ALGORITHM_H
