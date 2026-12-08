#include <krypton/core/symmetric/modes/cipher_mode.h>

#include <krypton/core/base/bit_operations.h>
#include <krypton/core/base/counter.h>
#include <krypton/core/base/parallel_for.h>

#include <algorithm>
#include <stdexcept>
#include <utility>


namespace krypton::core {

    ICipherModeStrategy::~ICipherModeStrategy() = default;

    ECBCipherStrategy::ECBCipherStrategy() = default;

    auto ECBCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        ParallelFor(in.size() / block_size, [&] (const std::size_t i) {
            cipher.EncryptBlock(in.subspan(i * block_size, block_size), out.subspan(i * block_size, block_size));
        });
    }

    auto ECBCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        ParallelFor(in.size() / block_size, [&] (const std::size_t i) {
            cipher.DecryptBlock(in.subspan(i * block_size, block_size), out.subspan(i * block_size, block_size));
        });
    }

    auto ECBCipherStrategy::ResetState() -> void {}

    auto ECBCipherStrategy::RequiresPadding() const -> bool {
        return true;
    }

    CBCCipherStrategy::CBCCipherStrategy(
        std::vector<std::uint8_t> iv
    ) : init_iv_(std::move(iv)) {
        curr_iv_ = init_iv_;
    }

    auto CBCCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        for (std::size_t i = 0; i < in.size(); i += block_size) {
            auto out_block = out.subspan(i, block_size);

            Xor(out_block, in.subspan(i, block_size), curr_iv_);

            cipher.EncryptBlock(out_block, out_block);

            std::copy_n(out_block.begin(), block_size, curr_iv_.begin());
        }
    }

    auto CBCCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        std::vector<std::uint8_t> next_iv(in.end() - block_size, in.end());

        ParallelFor(in.size() / block_size, [&](const std::size_t i) {
            const auto in_block = in.subspan(i * block_size, block_size);
            const auto out_block = out.subspan(i * block_size, block_size);

            cipher.DecryptBlock(in_block, out_block);

            const auto prev_block =
                (i == 0) ? std::span<const std::uint8_t>(curr_iv_)
                         : in.subspan((i - 1) * block_size, block_size);

            Xor(out_block, prev_block);
        });

        curr_iv_ = std::move(next_iv);
    }

    auto CBCCipherStrategy::ResetState() -> void {
        curr_iv_ = init_iv_;
    }

    auto CBCCipherStrategy::RequiresPadding() const -> bool {
        return true;
    }

    PCBCCipherStrategy::PCBCCipherStrategy(
        std::vector<std::uint8_t> iv
    ) : init_iv_(std::move(iv)) {
        curr_iv_ = init_iv_;
    }

    auto PCBCCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        std::vector<std::uint8_t> tmp(block_size);
        for (std::size_t i = 0; i < in.size(); i += block_size) {
            const auto in_block = in.subspan(i, block_size);
            const auto out_block = out.subspan(i, block_size);

            Xor(out_block, in_block, curr_iv_);

            cipher.EncryptBlock(out_block, tmp);
            std::copy_n(tmp.begin(), block_size, out_block.begin());

            Xor(curr_iv_, in_block, out_block);
        }
    }

    auto PCBCCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        for (std::size_t i = 0; i < in.size(); i += block_size) {
            const auto in_block = in.subspan(i, block_size);
            const auto out_block = out.subspan(i, block_size);

            cipher.DecryptBlock(in_block, out_block);

            Xor(out_block, curr_iv_);

            Xor(curr_iv_, in_block, out_block);
        }
    }

    auto PCBCCipherStrategy::ResetState() -> void {
        curr_iv_ = init_iv_;
    }

    auto PCBCCipherStrategy::RequiresPadding() const -> bool {
        return true;
    }

    CFBCipherStrategy::CFBCipherStrategy(
        std::vector<std::uint8_t> iv
    ) : init_iv_(std::move(iv)) {
        curr_iv_ = init_iv_;
    }

    auto CFBCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        for (std::size_t i = 0; i < in.size(); i += block_size) {
            const auto in_block = in.subspan(i, block_size);
            const auto out_block = out.subspan(i, block_size);

            cipher.EncryptBlock(curr_iv_, out_block);

            Xor(out_block, in_block);

            std::copy_n(out_block.begin(), block_size, curr_iv_.begin());
        }
    }

    auto CFBCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        if (in.empty()) {
            return;
        }
        const std::size_t block_size = cipher.BlockSize();

        std::vector<std::uint8_t> next_iv(in.end() - block_size, in.end());

        ParallelFor(in.size() / block_size, [&](std::size_t i) {
            const auto in_block = in.subspan(i * block_size, block_size);
            const auto out_block = out.subspan(i * block_size, block_size);

            const auto prev_block = (i == 0) ? std::span<const std::uint8_t>(curr_iv_)
                                                             : in.subspan((i - 1) * block_size, block_size);

            cipher.EncryptBlock(prev_block, out_block);
            Xor(out_block, in_block);
        });

        curr_iv_ = std::move(next_iv);
    }

    auto CFBCipherStrategy::ResetState() -> void {
        curr_iv_ = init_iv_;
    }

    auto CFBCipherStrategy::RequiresPadding() const -> bool {
        return false;
    }

    OFBCipherStrategy::OFBCipherStrategy(
        std::vector<std::uint8_t> iv
    ) : init_iv_(std::move(iv)) {
        curr_iv_ = init_iv_;
    }

    auto OFBCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        for (std::size_t i = 0; i < in.size(); i += block_size) {
            const auto out_block = out.subspan(i, block_size);

            cipher.EncryptBlock(curr_iv_, curr_iv_);

            Xor(out_block, in.subspan(i, block_size), curr_iv_);
        }
    }

    auto OFBCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        EncryptChunk(in, out, cipher);
    }

    auto OFBCipherStrategy::ResetState() -> void {
        curr_iv_ = init_iv_;
    }

    auto OFBCipherStrategy::RequiresPadding() const -> bool {
        return false;
    }

    CTRCipherStrategy::CTRCipherStrategy(
        std::vector<std::uint8_t> iv
    ) : init_iv_(std::move(iv)),
        block_index_(0) {}

    auto CTRCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();
        const auto chunk_start_idx = block_index_;

        ParallelFor(in.size() / block_size, [&] (std::size_t i) -> void {
            std::vector<std::uint8_t> counter = init_iv_;
            AddToCounter(counter, chunk_start_idx + i);

            const auto out_block = out.subspan(i * block_size, block_size);

            cipher.EncryptBlock(counter, out_block);

            Xor(out_block, in.subspan(i * block_size, block_size));
        });

        block_index_ += in.size() / block_size;
    }

    auto CTRCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        EncryptChunk(in, out, cipher);
    }

    auto CTRCipherStrategy::ResetState() -> void {
        block_index_ = 0;
    }

    auto CTRCipherStrategy::RequiresPadding() const -> bool {
        return false;
    }

    RandomDeltaCipherStrategy::RandomDeltaCipherStrategy(
        std::vector<std::uint8_t> iv,
        const std::uint64_t delta
    ) : init_iv_(std::move(iv)),
        block_index_(0),
        delta_(delta) {}

    auto RandomDeltaCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();
        const auto chunk_start_index = block_index_;

        ParallelFor(in.size() / block_size, [&] (const std::size_t i) {
            std::vector<std::uint8_t> counter = init_iv_;
            AddCounterProduct(counter, chunk_start_index + i, delta_);

            const auto out_block = out.subspan(i * block_size, block_size);

            cipher.EncryptBlock(counter, out_block);

            Xor(out_block, in.subspan(i * block_size, block_size));
        });

        block_index_ += in.size() / block_size;
    }

    auto RandomDeltaCipherStrategy::DecryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        EncryptChunk(in, out, cipher);
    }

    auto RandomDeltaCipherStrategy::ResetState() -> void {
        block_index_ = 0;
    }

    auto RandomDeltaCipherStrategy::RequiresPadding() const -> bool {
        return false;
    }

    auto CipherModeFactory::Create(
        CipherMode mode,
        const CipherParams &params
    ) -> std::unique_ptr<ICipherModeStrategy> {
        if (mode == CipherMode::RandomDelta && params.additional_args.empty()) {
            throw std::runtime_error("[ERROR] Delta value not provided for `RandomDelta` cipher mode!");
        }

        switch (mode) {
            case CipherMode::ECB: {
                return std::make_unique<ECBCipherStrategy>();
            }
            case CipherMode::CBC: {
                return std::make_unique<CBCCipherStrategy>(params.iv);
            }
            case CipherMode::PCBC: {
                return std::make_unique<PCBCCipherStrategy>(params.iv);
            }
            case CipherMode::CFB: {
                return std::make_unique<CFBCipherStrategy>(params.iv);
            }
            case CipherMode::OFB: {
                return std::make_unique<OFBCipherStrategy>(params.iv);
            }
            case CipherMode::CTR: {
                return std::make_unique<CTRCipherStrategy>(params.iv);
            }
            case CipherMode::RandomDelta: {
                std::uint64_t delta = std::any_cast<std::uint64_t>(params.additional_args.front());

                return std::make_unique<RandomDeltaCipherStrategy>(params.iv, delta);
            }
            default: {
                throw std::runtime_error("[ERROR] Unknown cipher mode!");
            }
        }
    }

} // namespace krypton::core
