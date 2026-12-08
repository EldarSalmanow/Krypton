#include <krypton/core/protocols/payload_codec.h>

#include <krypton/core/base/byte_order.h>

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace krypton::core {
    namespace {
        constexpr auto LENGTH_BYTES = sizeof(std::uint32_t);
        constexpr auto HEADER_BYTES = 2 * LENGTH_BYTES;
    }

    auto EncodePayload(PayloadView payload) -> std::vector<std::uint8_t> {
        constexpr auto MAX_LENGTH = std::numeric_limits<std::uint32_t>::max();
        if (payload.name.size() > MAX_LENGTH || payload.data.size() > MAX_LENGTH) {
            throw std::invalid_argument("Message is too large");
        }
        std::vector<std::uint8_t> bytes;
        bytes.reserve(HEADER_BYTES + payload.name.size() + payload.data.size());
        bytes.resize(HEADER_BYTES);
        StoreLittleEndian(static_cast<std::uint32_t>(payload.name.size()), std::span(bytes).first(LENGTH_BYTES));
        StoreLittleEndian(static_cast<std::uint32_t>(payload.data.size()), std::span(bytes).subspan(LENGTH_BYTES));
        bytes.insert(bytes.end(), payload.name.begin(), payload.name.end());
        bytes.insert(bytes.end(), payload.data.begin(), payload.data.end());
        return bytes;
    }

    auto DecodePayload(std::span<const std::uint8_t> bytes) -> PayloadView {
        if (bytes.size() < HEADER_BYTES) {
            throw std::invalid_argument("Invalid message header");
        }
        const auto name_size = LoadLittleEndian<std::uint32_t>(bytes.first(LENGTH_BYTES));
        const auto data_size = LoadLittleEndian<std::uint32_t>(bytes.subspan(LENGTH_BYTES, LENGTH_BYTES));
        const auto body = bytes.subspan(HEADER_BYTES);
        if (name_size > body.size() || data_size > body.size() - name_size) {
            throw std::invalid_argument("Invalid message length");
        }
        const auto data = body.subspan(name_size, data_size);
        if (!std::ranges::all_of(body.subspan(name_size).subspan(data_size), [](auto byte) { return byte == 0; })) {
            throw std::invalid_argument("Invalid message padding");
        }
        return {{reinterpret_cast<const char *>(body.data()), name_size}, data};
    }
}
