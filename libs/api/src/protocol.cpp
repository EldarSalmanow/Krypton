#include <krypton/api/protocol.h>


namespace krypton::api {

    auto MakeBearerHeader(std::string_view token) -> std::string {
        std::string header;
        header.reserve(AUTH_BEARER_PREFIX.size() + token.size());
        header.append(AUTH_BEARER_PREFIX);
        header.append(token);

        return header;
    }

    auto ExtractBearerToken(
        std::string_view header_value
    ) -> std::optional<std::string_view> {
        if (!header_value.starts_with(AUTH_BEARER_PREFIX)) {
            return std::nullopt;
        }

        const auto token = header_value.substr(AUTH_BEARER_PREFIX.size());

        if (token.empty()) {
            return std::nullopt;
        }

        return token;
    }

} // namespace krypton::api
