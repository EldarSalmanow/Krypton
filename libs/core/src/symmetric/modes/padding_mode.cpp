#include <krypton/core/symmetric/modes/padding_mode.h>

#include <krypton/core/base/random.h>

#include <algorithm>
#include <stdexcept>


namespace krypton::core {

    IPaddingStrategy::~IPaddingStrategy() = default;

    AnsiX923PaddingStrategy::AnsiX923PaddingStrategy() = default;

    auto AnsiX923PaddingStrategy::ApplyPadding(
        std::span<std::uint8_t> block,
        std::size_t valid_bytes
    ) const -> void {
        const std::size_t padding_length = block.size() - valid_bytes;

        std::fill(block.begin() + valid_bytes, block.end() - 1, 0x00);

        block.back() = static_cast<std::uint8_t>(padding_length);
    }

    auto AnsiX923PaddingStrategy::RemovePadding(
        std::span<const std::uint8_t> block
    ) const -> std::span<const std::uint8_t> {
        if (block.empty()) {
            return block;
        }

        const std::uint8_t padding_length = block.back();

        if (padding_length == 0 || padding_length > block.size()) {
            throw std::runtime_error("[ERROR] Invalid ANSI X.923 padding length!");
        }

        for (std::size_t i = block.size() - padding_length; i < block.size() - 1; ++i) {
            if (block[i] != 0x00) {
                throw std::runtime_error("[ERROR] Corrupted ANSI X.923 padding bytes!");
            }
        }

        return block.first(block.size() - padding_length);
    }

    ISO10126PaddingStrategy::ISO10126PaddingStrategy() = default;

    auto ISO10126PaddingStrategy::ApplyPadding(
        std::span<std::uint8_t> block,
        std::size_t valid_bytes
    ) const -> void {
        const std::size_t padding_length = block.size() - valid_bytes;

        if (padding_length > 1) {
            FillRandomBytes(block.subspan(valid_bytes, padding_length - 1));
        }

        block.back() = static_cast<std::uint8_t>(padding_length);
    }

    auto ISO10126PaddingStrategy::RemovePadding(
        std::span<const std::uint8_t> block
    ) const -> std::span<const std::uint8_t> {
        if (block.empty()) {
            return block;
        }

        const std::uint8_t padding_length = block.back();

        if (padding_length == 0 || padding_length > block.size()) {
            throw std::runtime_error("[ERROR] Invalid ISO 10126 padding length!");
        }

        return block.first(block.size() - padding_length);
    }

    PKCS7PaddingStrategy::PKCS7PaddingStrategy() = default;

    auto PKCS7PaddingStrategy::ApplyPadding(
        std::span<std::uint8_t> block,
        std::size_t valid_bytes
    ) const -> void {
        const std::size_t padding_length = block.size() - valid_bytes;

        std::fill(block.begin() + valid_bytes, block.end(), static_cast<std::uint8_t>(padding_length));
    }

    auto PKCS7PaddingStrategy::RemovePadding(
        std::span<const std::uint8_t> block
    ) const -> std::span<const std::uint8_t> {
        if (block.empty()) {
            return block;
        }

        const std::uint8_t padding_length = block.back();

        if (padding_length == 0 || padding_length > block.size()) {
            throw std::runtime_error("[ERROR] Invalid PKCS7 padding length!");
        }

        for (std::size_t i = block.size() - padding_length; i < block.size(); ++i) {
            if (block[i] != padding_length) {
                throw std::runtime_error("[ERROR] Corrupted PKCS7 padding!");
            }
        }

        return block.first(block.size() - padding_length);
    }

    ZerosPaddingStrategy::ZerosPaddingStrategy() = default;

    auto ZerosPaddingStrategy::ApplyPadding(
        std::span<std::uint8_t> block,
        std::size_t valid_bytes
    ) const -> void {
        std::fill(block.begin() + valid_bytes, block.end(), 0x00);
    }

    auto ZerosPaddingStrategy::RemovePadding(
        std::span<const std::uint8_t> block
    ) const -> std::span<const std::uint8_t> {
        return block;
    }

    auto PaddingModeFactory::Create(
        PaddingMode mode
    ) -> std::unique_ptr<IPaddingStrategy> {
        switch (mode) {
            case PaddingMode::ANSI_X923: {
                return std::make_unique<AnsiX923PaddingStrategy>();
            }
            case PaddingMode::ISO_10126: {
                return std::make_unique<ISO10126PaddingStrategy>();
            }
            case PaddingMode::PKCS7: {
                return std::make_unique<PKCS7PaddingStrategy>();
            }
            case PaddingMode::Zeros: {
                return std::make_unique<ZerosPaddingStrategy>();
            }
            default: {
                throw std::runtime_error("[ERROR] Unknown padding mode!");
            }
        }
    }

} // namespace krypton::core
