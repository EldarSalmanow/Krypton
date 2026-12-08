#include <krypton/core/digest/key_derivation.h>

#include <sodium/utils.h>

#include <algorithm>
#include <stdexcept>


namespace krypton::core {

    auto WipeKey(std::span<std::uint8_t> key) -> void {
        sodium_memzero(key.data(), key.size());
    }

    auto TruncationKDF::DeriveKey(
        std::span<const std::uint8_t> input_key,
        std::uint64_t output_key_size_bytes,
        std::span<const std::uint8_t>,
        std::span<const std::uint8_t>
    ) const -> std::vector<std::uint8_t> {
        if (input_key.empty() && output_key_size_bytes != 0) {
            throw std::invalid_argument("Input key is empty");
        }
        std::vector<std::uint8_t> output_key(output_key_size_bytes, 0);

        std::copy_n(input_key.begin(), std::min(input_key.size(), output_key_size_bytes), output_key.begin());

        for (std::uint64_t i = std::min(input_key.size(), output_key_size_bytes); i < output_key_size_bytes; ++i) {
            output_key[i] = output_key[i % input_key.size()] ^ static_cast<std::uint8_t>(i);
        }

        return output_key;
    }

}
