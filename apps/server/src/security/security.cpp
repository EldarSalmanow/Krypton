#include <krypton/security/security.h>

#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/params.h>
#include <openssl/rand.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>


namespace krypton::server::security {
    namespace {
        using Salt = std::array<unsigned char, 16>;
        using DigestBytes = std::array<unsigned char, 32>;

        constexpr std::string_view HASH_PREFIX = "$argon2id$v=19$m=65536,t=3,p=1$";
        constexpr std::string_view HEX = "0123456789abcdef";

        auto EncodeHex(std::span<const unsigned char> bytes) -> std::string {
            std::string result;
            result.reserve(2 * bytes.size());
            for (const auto byte : bytes) {
                result.push_back(HEX[byte >> 4]);
                result.push_back(HEX[byte & 0x0f]);
            }
            return result;
        }

        auto DecodeHex(std::string_view hex, std::span<unsigned char> bytes) -> bool {
            if (hex.size() != 2 * bytes.size()) {
                return false;
            }
            for (std::size_t i = 0; i < bytes.size(); ++i) {
                const auto high = HEX.find(hex[2 * i]);
                const auto low = HEX.find(hex[2 * i + 1]);
                if (high == HEX.npos || low == HEX.npos) {
                    return false;
                }
                bytes[i] = static_cast<unsigned char>(high * 16 + low);
            }
            return true;
        }

        auto Randomize(std::span<unsigned char> bytes) -> void {
            if (RAND_bytes(bytes.data(), static_cast<int>(bytes.size())) != 1) {
                throw std::runtime_error("OpenSSL random generation failed");
            }
        }

        auto Derive(std::string_view password, Salt salt) -> DigestBytes {
            const std::unique_ptr<EVP_KDF, decltype(&EVP_KDF_free)> algorithm(
                EVP_KDF_fetch(nullptr, "ARGON2ID", nullptr), EVP_KDF_free
            );
            if (!algorithm) {
                throw std::runtime_error("OpenSSL Argon2id provider is unavailable");
            }
            const std::unique_ptr<EVP_KDF_CTX, decltype(&EVP_KDF_CTX_free)> context(
                EVP_KDF_CTX_new(algorithm.get()), EVP_KDF_CTX_free
            );

            std::uint32_t memory = 65536;
            std::uint32_t iterations = 3;
            std::uint32_t lanes = 1;
            std::uint32_t version = 19;
            const OSSL_PARAM params[] = {
                OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_PASSWORD, const_cast<char *>(password.data()), password.size()),
                OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, salt.data(), salt.size()),
                OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_MEMCOST, &memory),
                OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ITER, &iterations),
                OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_LANES, &lanes),
                OSSL_PARAM_construct_uint32(OSSL_KDF_PARAM_ARGON2_VERSION, &version),
                OSSL_PARAM_construct_end()
            };
            DigestBytes digest{};
            if (!context || EVP_KDF_derive(context.get(), digest.data(), digest.size(), params) != 1) {
                throw std::runtime_error("OpenSSL Argon2id derivation failed");
            }
            return digest;
        }
    } // namespace

    auto Argon2PasswordHasher::Hash(std::string_view password) const -> std::string {
        Salt salt{};
        Randomize(salt);
        return std::string(HASH_PREFIX) + EncodeHex(salt) + '$' + EncodeHex(Derive(password, salt));
    }

    auto Argon2PasswordHasher::Verify(std::string_view password, std::string_view hash) const -> bool {
        if (!hash.starts_with(HASH_PREFIX)) {
            return false;
        }
        hash.remove_prefix(HASH_PREFIX.size());
        const auto separator = hash.find('$');
        Salt salt{};
        DigestBytes expected{};
        if (separator == hash.npos || !DecodeHex(hash.substr(0, separator), salt) ||
            !DecodeHex(hash.substr(separator + 1), expected)) {
            return false;
        }
        const auto actual = Derive(password, salt);
        return CRYPTO_memcmp(actual.data(), expected.data(), actual.size()) == 0;
    }

    auto SessionTokens::Generate() const -> std::string {
        DigestBytes token{};
        Randomize(token);
        return EncodeHex(token);
    }

    auto SessionTokens::Digest(std::string_view token) const -> std::string {
        DigestBytes digest{};
        std::size_t size = 0;
        if (EVP_Q_digest(nullptr, "SHA256", nullptr, token.data(), token.size(), digest.data(), &size) != 1 ||
            size != digest.size()) {
            throw std::runtime_error("OpenSSL SHA-256 failed");
        }
        return EncodeHex(digest);
    }

} // namespace krypton::server::security
