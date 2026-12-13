#ifndef KRYPTON_API_VALIDATION_H
#define KRYPTON_API_VALIDATION_H

#include <string_view>


namespace krypton::api {

    [[nodiscard]] auto IsValidUUID(std::string_view value) -> bool;
    [[nodiscard]] auto IsValidLogin(std::string_view login) -> bool;
    [[nodiscard]] auto IsValidPassword(std::string_view password) -> bool;

} // namespace krypton::api

#endif //KRYPTON_API_VALIDATION_H
