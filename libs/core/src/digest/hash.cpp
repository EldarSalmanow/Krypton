#include <krypton/core/digest/hash.h>

#include <krypton/core/private/sodium_init.h>

#include <sodium.h>

#include <array>
#include <stdexcept>


namespace krypton::core {
    namespace {
        constexpr auto PASSWORD_PASSES = 3;
        constexpr auto PASSWORD_MEMORY = 64 * 1024 * 1024;
        constexpr auto PASSWORD_ALGORITHM = crypto_pwhash_ALG_ARGON2ID13;
    } // namespace

    auto Argon2Hasher::Hash(
        const std::string &password
    ) const -> std::string {
        detail::InitSodium();
        std::array<char, crypto_pwhash_STRBYTES> hash{};
        if (crypto_pwhash_str_alg(hash.data(), password.data(), password.size(),
                                  PASSWORD_PASSES, PASSWORD_MEMORY, PASSWORD_ALGORITHM) != 0) {
            throw std::runtime_error("[ERROR] Could not hash password!");
        }
        return hash.data();
    }

    auto Argon2Hasher::Verify(
        const std::string &password,
        const std::string &hash
    ) const -> bool {
        detail::InitSodium();

        return crypto_pwhash_str_verify(hash.c_str(), password.data(), password.size()) == 0;
    }

} // namespace krypton::core
