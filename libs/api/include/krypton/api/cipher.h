#ifndef KRYPTON_API_CIPHER_H
#define KRYPTON_API_CIPHER_H

#include <chat.pb.h>

#include <string>
#include <string_view>


namespace krypton::api {

    inline constexpr std::size_t CHAT_DH_PUBLIC_KEY_BYTES = 256;
    inline constexpr unsigned CHAT_DH_GENERATOR = 2;
    extern const char CHAT_DH_PRIME[];

    auto IsValidCipherSettings(
        const v1::CipherSettings &cipher
    ) -> bool;

    auto IvSize(
        const v1::CipherSettings &cipher
    ) -> std::size_t;

    auto ToString(
        v1::CipherAlgorithm algorithm
    ) -> std::string_view;

    auto ToString(
        v1::CipherMode mode
    ) -> std::string_view;

    auto ToString(
        v1::PaddingMode padding
    ) -> std::string_view;

    auto FormatCipherSummary(
        const v1::CipherSettings &cipher
    ) -> std::string;

} // namespace krypton::api

#endif //KRYPTON_API_CIPHER_H
