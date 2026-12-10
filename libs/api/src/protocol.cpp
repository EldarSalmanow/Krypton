#include <krypton/api/protocol.h>

#include <cctype>
#include <stdexcept>


namespace krypton::api {

    auto MakeBearerHeader(std::string_view token) -> std::string {
        std::string header;
        header.reserve(AUTH_BEARER_PREFIX.size() + token.size());
        header.append(AUTH_BEARER_PREFIX);
        header.append(token);
        return header;
    }

    auto ExtractBearerToken(std::string_view header_value) -> std::optional<std::string_view> {
        if (!header_value.starts_with(AUTH_BEARER_PREFIX)) {
            return std::nullopt;
        }
        const auto token = header_value.substr(AUTH_BEARER_PREFIX.size());
        if (token.empty()) {
            return std::nullopt;
        }
        return token;
    }

    auto IsValidUUID(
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

    auto IsValidLogin(std::string_view login) -> bool {
        if (login.size() < 3 || login.size() > 32) {
            return false;
        }
        for (const unsigned char ch : login) {
            if (!std::isalnum(ch) && ch != '_' && ch != '-' && ch != '.') {
                return false;
            }
        }
        return true;
    }

    auto IsValidPassword(std::string_view password) -> bool {
        return !password.empty() && password.size() <= 1024;
    }

    auto IsValidCipherSettings(const v1::CipherSettings &cipher) -> bool {
        return v1::CipherAlgorithm_IsValid(cipher.algorithm()) &&
               cipher.algorithm() != v1::CIPHER_ALGORITHM_UNSPECIFIED &&
               v1::CipherMode_IsValid(cipher.mode()) &&
               cipher.mode() != v1::CIPHER_MODE_UNSPECIFIED &&
               v1::PaddingMode_IsValid(cipher.padding()) &&
               cipher.padding() != v1::PADDING_MODE_UNSPECIFIED;
    }

    auto ExpectedIvSize(const v1::CipherSettings &cipher) -> std::size_t {
        if (!IsValidCipherSettings(cipher)) {
            throw std::invalid_argument("Invalid cipher settings");
        }
        if (cipher.mode() == v1::CIPHER_MODE_ECB) {
            return 0;
        }
        switch (cipher.algorithm()) {
            case v1::CIPHER_ALGORITHM_MACGUFFIN: return 8;
            case v1::CIPHER_ALGORITHM_RC6:       return 16;
            default: throw std::invalid_argument("Unsupported cipher algorithm");
        }
    }

    auto ToString(v1::CipherAlgorithm algorithm) -> std::string_view {
        switch (algorithm) {
            case v1::CIPHER_ALGORITHM_MACGUFFIN: return "MacGuffin";
            case v1::CIPHER_ALGORITHM_RC6:       return "RC6";
            default:                             return "Unknown";
        }
    }

    auto ToString(v1::CipherMode mode) -> std::string_view {
        switch (mode) {
            case v1::CIPHER_MODE_ECB:          return "ECB";
            case v1::CIPHER_MODE_CBC:          return "CBC";
            case v1::CIPHER_MODE_PCBC:         return "PCBC";
            case v1::CIPHER_MODE_CFB:          return "CFB";
            case v1::CIPHER_MODE_OFB:          return "OFB";
            case v1::CIPHER_MODE_CTR:          return "CTR";
            case v1::CIPHER_MODE_RANDOM_DELTA: return "Random Delta";
            default:                           return "Unknown";
        }
    }

    auto ToString(v1::PaddingMode padding) -> std::string_view {
        switch (padding) {
            case v1::PADDING_MODE_ANSI_X923: return "ANSI X.923";
            case v1::PADDING_MODE_ISO_10126: return "ISO 10126";
            case v1::PADDING_MODE_PKCS7:     return "PKCS7";
            case v1::PADDING_MODE_ZEROS:     return "Zeros";
            default:                         return "Unknown";
        }
    }

    auto FormatCipherSummary(const v1::CipherSettings &cipher) -> std::string {
        std::string result;
        result.reserve(40);
        result.append(ToString(cipher.algorithm()));
        result.append(" / ");
        result.append(ToString(cipher.mode()));
        result.append(" / ");
        result.append(ToString(cipher.padding()));
        return result;
    }

} // namespace krypton::api
