#ifndef KRYPTON_PADDING_MODE_H
#define KRYPTON_PADDING_MODE_H

#include <krypton/core/symmetric/cipher_settings.h>

#include <cstdint>
#include <memory>
#include <span>


namespace krypton::core {

    class IPaddingStrategy {
    public:
        virtual ~IPaddingStrategy();

    public:
        virtual auto ApplyPadding(
            std::span<std::uint8_t> block,
            std::size_t valid_bytes
        ) const -> void = 0;

        virtual auto RemovePadding(
            std::span<const std::uint8_t> block
        ) const -> std::span<const std::uint8_t> = 0;
    };

    // ANSI - 0 + size
    class AnsiX923PaddingStrategy : public IPaddingStrategy {
    public:
        AnsiX923PaddingStrategy();

    public:
        auto ApplyPadding(
            std::span<std::uint8_t> block,
            std::size_t valid_bytes
        ) const -> void override;

        auto RemovePadding(
            std::span<const std::uint8_t> block
        ) const -> std::span<const std::uint8_t> override;
    };

    // ISO - random + size
    class ISO10126PaddingStrategy : public IPaddingStrategy {
    public:
        ISO10126PaddingStrategy();

    public:
        auto ApplyPadding(
            std::span<std::uint8_t> block,
            std::size_t valid_bytes
        ) const -> void override;

        auto RemovePadding(
            std::span<const std::uint8_t> block
        ) const -> std::span<const std::uint8_t> override;
    };

    // PKCS - size
    class PKCS7PaddingStrategy : public IPaddingStrategy {
    public:
        PKCS7PaddingStrategy();

    public:
        auto ApplyPadding(
            std::span<std::uint8_t> block,
            std::size_t valid_bytes
        ) const -> void override;

        auto RemovePadding(
            std::span<const std::uint8_t> block
        ) const -> std::span<const std::uint8_t> override;
    };

    // Zeros - zero :)
    class ZerosPaddingStrategy : public IPaddingStrategy {
    public:
        ZerosPaddingStrategy();

    public:
        auto ApplyPadding(
            std::span<std::uint8_t> block,
            std::size_t valid_bytes
        ) const -> void override;

        auto RemovePadding(
            std::span<const std::uint8_t> block
        ) const -> std::span<const std::uint8_t> override;
    };

    class PaddingModeFactory {
    public:
        static auto Create(
            PaddingMode mode
        ) -> std::unique_ptr<IPaddingStrategy>;
    };

} // namespace krypton::core

#endif //KRYPTON_PADDING_MODE_H
