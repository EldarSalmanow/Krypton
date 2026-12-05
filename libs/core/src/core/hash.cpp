#include <krypton/core/hash.h>

#include <stdexcept>


namespace krypton::core {

    auto Argon2Hasher::Hash(
        const std::string &data
    ) const -> std::string {
        throw std::runtime_error("[ERROR]: Unimplemented!");
    }

    auto Argon2Hasher::Verify(
        const std::string &data,
        const std::string &hash
    ) const -> bool {
        throw std::runtime_error("[ERROR]: Unimplemented!");
    }

}
