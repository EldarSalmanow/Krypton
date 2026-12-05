#ifndef KRYPTON_BLOCK_CIPHER_H
#define KRYPTON_BLOCK_CIPHER_H

#include <cstddef>
#include <cstdint>
#include <span>


namespace krypton::core {

    class ISymmetricBlockCipher {
    public:
        virtual ~ISymmetricBlockCipher() = default;

    public:
        // Set a key before processing a block. Both spans must have BlockSize() bytes.
        virtual auto EncryptBlock(
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output
        ) const -> void = 0;

        virtual auto DecryptBlock(
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output
        ) const -> void = 0;

        virtual auto SetEncryptionKey(
            std::span<const std::uint8_t> key
        ) -> void = 0;

        virtual auto SetDecryptionKey(
            std::span<const std::uint8_t> key
        ) -> void = 0;

        virtual auto BlockSize() const -> std::size_t = 0;
    };

} // namespace krypton::core

#endif //KRYPTON_BLOCK_CIPHER_H
