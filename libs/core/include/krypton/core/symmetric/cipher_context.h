#ifndef KRYPTON_CIPHER_CONTEXT_H
#define KRYPTON_CIPHER_CONTEXT_H

#include <cstdint>
#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <stop_token>
#include <vector>


namespace krypton::core {

    class ISymmetricBlockCipher;
    class ICipherModeStrategy;
    class IPaddingStrategy;

    class SymmetricCipherContext {
    public:
        using Progress = std::function<void(double)>;

    public:
        friend class CipherFactory;

    public:
        SymmetricCipherContext(
            std::unique_ptr<ISymmetricBlockCipher> cipher,
            std::unique_ptr<ICipherModeStrategy> mode_strategy,
            std::unique_ptr<IPaddingStrategy> padding_strategy
        );

        SymmetricCipherContext(const SymmetricCipherContext &) = delete;

    public:
        ~SymmetricCipherContext();

    public:
        auto Encrypt(
            std::vector<std::uint8_t> data,
            const Progress &progress = {},
            std::stop_token stop = {}
        ) -> std::vector<std::uint8_t>;

        auto Decrypt(
            std::vector<std::uint8_t> data,
            const Progress &progress = {},
            std::stop_token stop = {}
        ) -> std::vector<std::uint8_t>;

        auto EncryptAsync(
            std::vector<std::uint8_t> plain_text
        ) -> std::future<std::vector<std::uint8_t>>;

        auto DecryptAsync(
            std::vector<std::uint8_t> cipher_text
        ) -> std::future<std::vector<std::uint8_t>>;

        auto EncryptFileAsync(
            const std::filesystem::path &input_path,
            const std::filesystem::path &output_path
        ) -> std::future<void>;

        auto DecryptFileAsync(
            const std::filesystem::path &input_path,
            const std::filesystem::path &output_path
        ) -> std::future<void>;

    private:
        auto ProcessFileEncrypt(
            const std::filesystem::path &input_path,
            const std::filesystem::path &output_path
        ) -> void;

        auto ProcessFileDecrypt(
            const std::filesystem::path &input_path,
            const std::filesystem::path &output_path
        ) -> void;

    public:
        auto operator=(const SymmetricCipherContext &other) -> SymmetricCipherContext & = delete;

    private:
        std::unique_ptr<ISymmetricBlockCipher> cipher_;
        std::unique_ptr<ICipherModeStrategy> mode_strategy_;
        std::unique_ptr<IPaddingStrategy> padding_strategy_;
    };

} // namespace krypton::core

#endif //KRYPTON_CIPHER_CONTEXT_H
