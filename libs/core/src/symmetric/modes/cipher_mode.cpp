#include <krypton/core/symmetric/modes/cipher_mode.h>

#include <krypton/core/bytes.h>

#include <algorithm>
#include <future>
#include <stdexcept>
#include <thread>
#include <utility>


namespace krypton::core {

    namespace {

        template <typename Function>
        auto ParallelFor(std::size_t count, Function process) -> void {
            if (count == 0) {
                return;
            }

            const auto threads = std::min<std::size_t>(count, std::max(1u, std::thread::hardware_concurrency()));
            const auto chunk = (count + threads - 1) / threads;

            auto run = [&](std::size_t start) {
                const auto end = std::min(start + chunk, count);
                for (std::size_t i = start; i < end; ++i) {
                    process(i);
                }
            };

            std::vector<std::future<void>> workers;
            for (std::size_t start = chunk; start < count; start += chunk) {
                workers.push_back(std::async(std::launch::async, run, start));
            }

            run(0);

            for (auto &worker : workers) {
                worker.get();
            }
        }

    } // namespace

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
    ) : init_iv_(std::move(iv)),
        curr_iv_(init_iv_) {}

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
    ) : init_iv_(std::move(iv)),
        curr_iv_(init_iv_) {}

    auto PCBCCipherStrategy::EncryptChunk(
        std::span<const std::uint8_t> in,
        std::span<std::uint8_t> out,
        const ISymmetricBlockCipher &cipher
    ) -> void {
        const auto block_size = cipher.BlockSize();

        for (std::size_t i = 0; i < in.size(); i += block_size) {
            const auto in_block = in.subspan(i, block_size);
            const auto out_block = out.subspan(i, block_size);

            Xor(out_block, in_block, curr_iv_);

            cipher.EncryptBlock(out_block, out_block);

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
    ) : init_iv_(std::move(iv)),
        curr_iv_(init_iv_) {}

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
    ) : init_iv_(std::move(iv)),
        curr_iv_(init_iv_) {}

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
        const auto count = in.size() / block_size;

        ParallelFor(count, [&] (std::size_t i) -> void {
            auto counter = init_iv_;

            AddToCounter(counter, block_index_ + i);

            const auto in_block = in.subspan(i * block_size, block_size);
            const auto out_block = out.subspan(i * block_size, block_size);

            cipher.EncryptBlock(counter, out_block);

            Xor(out_block, in_block);
        });

        block_index_ += count;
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
        const auto count = in.size() / block_size;

        ParallelFor(count, [&] (std::size_t i) -> void {
            auto counter = init_iv_;

            AddToCounter(counter, block_index_ + i, delta_);

            const auto in_block = in.subspan(i * block_size, block_size);
            const auto out_block = out.subspan(i * block_size, block_size);

            cipher.EncryptBlock(counter, out_block);

            Xor(out_block, in_block);
        });

        block_index_ += count;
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
                if (!params.delta) {
                    throw std::invalid_argument("Missing Random Delta step");
                }

                return std::make_unique<RandomDeltaCipherStrategy>(params.iv, *params.delta);
            }
            default: {
                throw std::runtime_error("[ERROR] Unknown cipher mode!");
            }
        }
    }

} // namespace krypton::core
