#ifndef KRYPTON_PAYLOAD_CODEC_H
#define KRYPTON_PAYLOAD_CODEC_H

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace krypton::core {

    struct PayloadView {
        std::string_view name;
        std::span<const std::uint8_t> data;
    };

    auto EncodePayload(PayloadView payload) -> std::vector<std::uint8_t>;
    auto DecodePayload(std::span<const std::uint8_t> bytes) -> PayloadView;

}

#endif //KRYPTON_PAYLOAD_CODEC_H
