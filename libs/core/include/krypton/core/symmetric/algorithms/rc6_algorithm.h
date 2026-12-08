#ifndef KRYPTON_RC6_ALGORITHM_H
#define KRYPTON_RC6_ALGORITHM_H

#include <krypton/core/symmetric/interfaces/block_cipher.h>
#include <krypton/core/symmetric/interfaces/key_expander.h>


namespace krypton::core {

    /*
     *
     * RC6
     *
     * Philosophy (RC5):
     * "...exploit operations (such as rotations) that are efficiently implemented in modern processors"
     * Philosophy (RC6):
     * "...continue this trend & use 32-bit registers, because 32-bit integer multiplication now is efficiently implemented on processors"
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

    class RC6KeyExpander : public IKeyExpander {
    public:
        auto ExpandKey(
            std::span<const std::uint8_t> base_key
        ) const -> std::vector<std::vector<std::uint8_t>> override;
    };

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
        auto SetKey(
            std::span<const std::uint8_t> key
        ) -> void;

    private:
        std::vector<std::uint32_t> round_keys_;
    };

} // namespace krypton::core

#endif //KRYPTON_RC6_ALGORITHM_H
