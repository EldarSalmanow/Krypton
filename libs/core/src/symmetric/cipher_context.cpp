#include <krypton/core/symmetric/cipher_context.h>

#include <krypton/core/symmetric/modes/cipher_mode.h>
#include <krypton/core/symmetric/modes/padding_mode.h>

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <utility>


namespace krypton::core {
    namespace {
        auto CheckCancelled(std::stop_token stop) -> void {
            if (stop.stop_requested()) {
                throw std::runtime_error("Operation cancelled");
            }
        }

        auto ProcessChunks(
            ICipherModeStrategy &mode,
            const ISymmetricBlockCipher &cipher,
            std::span<const std::uint8_t> input,
            std::span<std::uint8_t> output,
            decltype(&ICipherModeStrategy::EncryptChunk) process,
            const SymmetricCipherContext::Progress &progress,
            std::stop_token stop
        ) -> void {
            if (!progress && !stop.stop_possible()) {
                (mode.*process)(input, output, cipher);
                return;
            }

            const auto chunk_size = 32 * 1024 * cipher.BlockSize();
            if (progress) {
                progress(0);
            }
            for (std::size_t offset = 0; offset < input.size(); offset += chunk_size) {
                CheckCancelled(stop);
                const auto size = std::min(chunk_size, input.size() - offset);
                (mode.*process)(input.subspan(offset, size), output.subspan(offset, size), cipher);
                if (progress) {
                    progress(static_cast<double>(offset + size) / input.size());
                }
            }
            CheckCancelled(stop);
            if (progress && input.empty()) {
                progress(1);
            }
        }
    } // namespace

    SymmetricCipherContext::SymmetricCipherContext(
        std::unique_ptr<ISymmetricBlockCipher> cipher,
        std::unique_ptr<ICipherModeStrategy> mode_strategy,
        std::unique_ptr<IPaddingStrategy> padding_strategy
    ) : cipher_(std::move(cipher)),
        mode_strategy_(std::move(mode_strategy)),
        padding_strategy_(std::move(padding_strategy)) {}

    SymmetricCipherContext::~SymmetricCipherContext() = default;

    auto SymmetricCipherContext::Encrypt(
        std::vector<std::uint8_t> data,
        const Progress &progress,
        std::stop_token stop
    ) -> std::vector<std::uint8_t> {
        CheckCancelled(stop);
        const auto block_size = cipher_->BlockSize();
        const auto tail = data.size() % block_size;
        const bool requires_padding = mode_strategy_->RequiresPadding();

        mode_strategy_->ResetState();

        if (requires_padding) {
            data.resize(data.size() + (block_size - tail), 0);

            padding_strategy_->ApplyPadding(std::span(data).last(block_size), tail);
        } else if (tail != 0) {
            data.resize(data.size() + (block_size - tail), 0);
        }

        std::vector<std::uint8_t> result(data.size());
        ProcessChunks(*mode_strategy_, *cipher_, data, result, &ICipherModeStrategy::EncryptChunk, progress, stop);

        if (!requires_padding && tail != 0) {
            result.resize(result.size() - (block_size - tail));
        }

        return result;
    }

    auto SymmetricCipherContext::Decrypt(
        std::vector<std::uint8_t> data,
        const Progress &progress,
        std::stop_token stop
    ) -> std::vector<std::uint8_t> {
        CheckCancelled(stop);
        const auto block_size = cipher_->BlockSize();
        const auto original_size = data.size();
        const auto tail = original_size % block_size;
        const bool requires_padding = mode_strategy_->RequiresPadding();

        mode_strategy_->ResetState();

        if (requires_padding && (original_size == 0 || tail != 0)) {
            throw std::invalid_argument("[ERROR] Ciphertext size must be a multiple of block size!");
        }

        if (!requires_padding && tail != 0) {
            data.resize(original_size + (block_size - tail), 0);
        }

        std::vector<std::uint8_t> result(data.size());
        ProcessChunks(*mode_strategy_, *cipher_, data, result, &ICipherModeStrategy::DecryptChunk, progress, stop);

        if (requires_padding) {
            auto valid_span = padding_strategy_->RemovePadding(std::span(result).last(block_size));

            result.resize(result.size() - block_size + valid_span.size());
        } else {
            result.resize(original_size);
        }

        return result;
    }

    auto SymmetricCipherContext::EncryptAsync(
        std::vector<std::uint8_t> plain_text
    ) -> std::future<std::vector<std::uint8_t>> {
        return std::async(std::launch::async, [this, data = std::move(plain_text)]() {
            return Encrypt(std::move(data));
        });
    }

    auto SymmetricCipherContext::DecryptAsync(
        std::vector<std::uint8_t> cipher_text
    ) -> std::future<std::vector<std::uint8_t>> {
        return std::async(std::launch::async, [this, data = std::move(cipher_text)]() {
            return Decrypt(std::move(data));
        });
    }

    auto SymmetricCipherContext::EncryptFileAsync(
        const std::filesystem::path &input_path,
        const std::filesystem::path &output_path
    ) -> std::future<void> {
        return std::async(std::launch::async, [this, input_path, output_path]() {
            return ProcessFileEncrypt(input_path, output_path);
        });
    }

    auto SymmetricCipherContext::DecryptFileAsync(
        const std::filesystem::path &input_path,
        const std::filesystem::path &output_path
    ) -> std::future<void> {
        return std::async(std::launch::async, [this, input_path, output_path]() {
            return ProcessFileDecrypt(input_path, output_path);
        });
    }

    auto SymmetricCipherContext::ProcessFileEncrypt(
        const std::filesystem::path &input_path,
        const std::filesystem::path &output_path
    ) -> void {
        std::ifstream in(input_path, std::ios::binary);
        std::ofstream out(output_path, std::ios::binary);

        if (!in || !out) {
            throw std::runtime_error("[ERROR] Failed to open files!");
        }

        const auto block_size = cipher_->BlockSize();
        const auto requires_padding = mode_strategy_->RequiresPadding();

        std::vector<std::uint8_t> in_buffer(1024 * block_size);
        std::vector<std::uint8_t> out_buffer(1024 * block_size);

        mode_strategy_->ResetState();

        auto is_eof = false;
        while (!is_eof) {
            in.read(reinterpret_cast<char*>(in_buffer.data()), in_buffer.size());

            const auto read_bytes = in.gcount();

            in.peek();
            is_eof = in.eof();

            if (read_bytes == 0 && (!requires_padding || !is_eof)) {
                break;
            }

            if (is_eof && requires_padding) {
                const auto tail = read_bytes % block_size;
                const auto padded_size = read_bytes + (block_size - tail);

                std::vector<std::uint8_t> final_in(padded_size, 0);
                std::copy_n(in_buffer.begin(), read_bytes, final_in.begin());

                padding_strategy_->ApplyPadding(std::span(final_in).last(block_size), tail);

                std::vector<std::uint8_t> final_out(padded_size);
                mode_strategy_->EncryptChunk(final_in, final_out, *cipher_);

                out.write(reinterpret_cast<const char*>(final_out.data()), padded_size);

                break;
            }

            if (read_bytes == 0) {
                break;
            }

            auto process_size = read_bytes;
            if (read_bytes % block_size != 0) {
                process_size += block_size - (read_bytes % block_size);

                std::fill(in_buffer.begin() + read_bytes, in_buffer.begin() + process_size, 0);
            }

            mode_strategy_->EncryptChunk(std::span(in_buffer).first(process_size), std::span(out_buffer).first(process_size), *cipher_);

            out.write(reinterpret_cast<const char*>(out_buffer.data()), requires_padding ? process_size : read_bytes);
        }
    }

    auto SymmetricCipherContext::ProcessFileDecrypt(
        const std::filesystem::path &input_path,
        const std::filesystem::path &output_path
    ) -> void {
        std::ifstream in(input_path, std::ios::binary);
        std::ofstream out(output_path, std::ios::binary);

        if (!in || !out) {
            throw std::runtime_error("[ERROR] Failed to open files!");
        }

        const auto block_size = cipher_->BlockSize();
        const bool requires_padding = mode_strategy_->RequiresPadding();

        std::vector<std::uint8_t> in_buf(1024 * block_size);
        std::vector<std::uint8_t> out_buf(1024 * block_size);

        mode_strategy_->ResetState();

        auto is_eof = false;
        while (!is_eof) {
            in.read(reinterpret_cast<char*>(in_buf.data()), in_buf.size());

            const auto read_bytes = in.gcount();

            in.peek();
            is_eof = in.eof();

            if (read_bytes == 0) {
                if (requires_padding) {
                    throw std::runtime_error("[ERROR] Padded ciphertext cannot be empty!");
                }
                break;
            }

            if (requires_padding && read_bytes % block_size != 0) {
                throw std::runtime_error("[ERROR] Corrupted file: size is not a multiple of block size!");
            }

            auto process_size = read_bytes;
            if (!requires_padding && read_bytes % block_size != 0) {
                process_size += block_size - (read_bytes % block_size);

                std::fill(in_buf.begin() + read_bytes, in_buf.begin() + process_size, 0);
            }

            auto in_chunk = std::span(in_buf).first(process_size);
            auto out_chunk = std::span(out_buf).first(process_size);

            mode_strategy_->DecryptChunk(in_chunk, out_chunk, *cipher_);

            if (is_eof && requires_padding) {
                auto valid_span = padding_strategy_->RemovePadding(out_chunk.last(block_size));

                out.write(reinterpret_cast<const char*>(out_chunk.data()), process_size - block_size);
                out.write(reinterpret_cast<const char*>(valid_span.data()), valid_span.size());
            } else {
                out.write(reinterpret_cast<const char*>(out_chunk.data()), requires_padding ? process_size : read_bytes);
            }
        }
    }

} // namespace krypton::core
