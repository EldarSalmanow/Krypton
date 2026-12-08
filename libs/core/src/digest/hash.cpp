#include <krypton/core/digest/hash.h>
#include <krypton/core/base/random.h>

#include <krypton/core/private/sodium_init.h>

#include <sodium.h>

#include <array>
#include <stdexcept>


namespace krypton::core {
    namespace {
        constexpr auto PASSWORD_PASSES = 3;
        constexpr auto PASSWORD_MEMORY = 64 * 1024 * 1024;
        constexpr auto PASSWORD_ALGORITHM = crypto_pwhash_ALG_ARGON2ID13;

        template<std::size_t Size>
        auto ToHex(
            const std::array<unsigned char, Size> &bytes
        ) -> std::string {
            std::array<char, 2 * Size + 1> hex{};
            return sodium_bin2hex(hex.data(), hex.size(), bytes.data(), bytes.size());
        }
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

    auto GenerateToken() -> std::string {
        std::array<unsigned char, 32> token{};
        FillRandomBytes(token);
        return ToHex(token);
    }

    auto Sha256Hex(
        std::string_view data
    ) -> std::string {
        detail::InitSodium();
        std::array<unsigned char, crypto_hash_sha256_BYTES> digest{};
        crypto_hash_sha256(digest.data(), reinterpret_cast<const unsigned char *>(data.data()), data.size());
        return ToHex(digest);
    }

} // namespace krypton::core
