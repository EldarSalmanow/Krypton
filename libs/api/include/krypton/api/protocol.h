#ifndef KRYPTON_API_PROTOCOL_H
#define KRYPTON_API_PROTOCOL_H

#include <optional>
#include <string>
#include <string_view>


namespace krypton::api {

    inline constexpr std::string_view AUTH_METADATA_KEY = "authorization";
    inline constexpr std::string_view AUTH_BEARER_PREFIX = "Bearer ";
    inline constexpr char STREAM_READY_METADATA_KEY[] = "krypton-ready";

    auto MakeBearerHeader(
        std::string_view token
    ) -> std::string;

    auto ExtractBearerToken(
        std::string_view header_value
    ) -> std::optional<std::string_view>;

} // namespace krypton::api

#endif //KRYPTON_API_PROTOCOL_H
