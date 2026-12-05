#ifndef KRYPTON_SERVER_VALIDATION_H
#define KRYPTON_SERVER_VALIDATION_H

#include <krypton/server/error.h>

#include <string_view>


namespace krypton::server {

    inline auto IsUuid(
        std::string_view value
    ) -> bool {
        constexpr std::string_view HEX = "0123456789abcdef";
        if (value.size() != 36) {
            return false;
        }
        for (std::size_t i = 0; i < value.size(); ++i) {
            const auto separator = i == 8 || i == 13 || i == 18 || i == 23;
            if (separator ? value[i] != '-' : HEX.find(value[i]) == HEX.npos) {
                return false;
            }
        }
        return true;
    }

    inline auto RequireUuid(
        std::string_view value
    ) -> void {
        if (!IsUuid(value)) {
            throw Error(ErrorCode::InvalidArgument, "Expected a UUID");
        }
    }

    inline auto IsValidLogin(
        std::string_view login
    ) -> bool {
        if (login.empty() || login.size() > 64) {
            return false;
        }
        for (const unsigned char ch : login) {
            if (ch < 0x20 || ch == 0x7f) {
                return false;
            }
        }
        return true;
    }

} // namespace krypton::server

#endif //KRYPTON_SERVER_VALIDATION_H
