#ifndef KRYPTON_API_VALIDATION_H
#define KRYPTON_API_VALIDATION_H

#include <string_view>


namespace krypton::api {

    auto IsValidUUID(
        std::string_view value
    ) -> bool;

    auto IsValidLogin(
        std::string_view login
    ) -> bool;

    auto IsValidPassword(
        std::string_view password
    ) -> bool;

} // namespace krypton::api

#endif //KRYPTON_API_VALIDATION_H
