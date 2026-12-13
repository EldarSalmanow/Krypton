#include <krypton/api/validation.h>

#include <cctype>


namespace krypton::api {

    auto IsValidUUID(
        std::string_view value
    ) -> bool {
        constexpr std::string_view HEX = "0123456789abcdef";

        if (value.size() != 36) {
            return false;
        }

        for (std::size_t i = 0; i < value.size(); ++i) {
            const auto separator = i == 8 || i == 13 || i == 18 || i == 23;

            if (separator) {
                if (value[i] != '-') {
                    return false;
                }
            } else if (HEX.find(value[i]) == HEX.npos) {
                return false;
            }
        }

        return true;
    }

    auto IsValidLogin(
        std::string_view login
    ) -> bool {
        if (login.size() < 3 || login.size() > 32) {
            return false;
        }

        for (const unsigned char symbol : login) {
            if (!std::isalnum(symbol) && symbol != '_' && symbol != '-' && symbol != '.') {
                return false;
            }
        }

        return true;
    }

    auto IsValidPassword(
        std::string_view password
    ) -> bool {
        return !password.empty() && password.size() <= 1024;
    }

} // namespace krypton::api
