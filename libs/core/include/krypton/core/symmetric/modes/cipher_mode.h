#ifndef KRYPTON_CIPHER_MODE_H
#define KRYPTON_CIPHER_MODE_H

#include <krypton/core/symmetric/cipher_settings.h>
#include <krypton/core/symmetric/interfaces/block_cipher.h>

#include <any>
#include <memory>
#include <vector>


namespace krypton::core {

    struct CipherParams {
        std::vector<std::uint8_t> iv;
        std::vector<std::any> additional_args;
    };

    class ICipherModeStrategy {
    public:
        virtual ~ICipherModeStrategy();

    public:
        virtual auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void = 0;

        virtual auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void = 0;

        virtual auto ResetState() -> void = 0;

        virtual auto RequiresPadding() const -> bool = 0;
    };

    class ECBCipherStrategy : public ICipherModeStrategy {
    public:
        ECBCipherStrategy();

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool override;
    };

    class CBCCipherStrategy : public ICipherModeStrategy {
    public:
        explicit CBCCipherStrategy(std::vector<std::uint8_t> iv);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::vector<std::uint8_t> curr_iv_;
    };

    class PCBCCipherStrategy : public ICipherModeStrategy {
    public:
        explicit PCBCCipherStrategy(std::vector<std::uint8_t> iv);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::vector<std::uint8_t> curr_iv_;
    };

    class CFBCipherStrategy : public ICipherModeStrategy {
    public:
        explicit CFBCipherStrategy(std::vector<std::uint8_t> iv);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::vector<std::uint8_t> curr_iv_;
    };

    class OFBCipherStrategy : public ICipherModeStrategy {
    public:
        explicit OFBCipherStrategy(std::vector<std::uint8_t> iv);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::vector<std::uint8_t> curr_iv_;
    };

    class CTRCipherStrategy : public ICipherModeStrategy {
    public:
        explicit CTRCipherStrategy(std::vector<std::uint8_t> iv);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::uint64_t block_index_;
    };

    class RandomDeltaCipherStrategy : public ICipherModeStrategy {
    public:
        RandomDeltaCipherStrategy(std::vector<std::uint8_t> iv,
                                  const std::uint64_t delta);

    public:
        auto EncryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto DecryptChunk(
            std::span<const std::uint8_t> in,
            std::span<std::uint8_t> out,
            const ISymmetricBlockCipher &cipher
        ) -> void override;

        auto ResetState() -> void override;

        auto RequiresPadding() const -> bool;

    private:
        std::vector<std::uint8_t> init_iv_;
        std::uint64_t block_index_;
        std::uint64_t delta_;
    };

    class CipherModeFactory {
    public:
        static auto Create(
            CipherMode mode,
            const CipherParams &params
        ) -> std::unique_ptr<ICipherModeStrategy>;
    };

} // namespace krypton::core

#endif //KRYPTON_CIPHER_MODE_H
