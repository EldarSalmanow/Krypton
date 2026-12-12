#ifndef KRYPTON_API_PROTOCOL_H
#define KRYPTON_API_PROTOCOL_H

#include <chat.pb.h>

#include <optional>
#include <string>
#include <string_view>


namespace krypton::api {

    // --- Сетевые константы и лимиты ---
    inline constexpr std::size_t MAX_ATTACHMENT_BYTES = 64 * 1024 * 1024;
    inline constexpr std::size_t CIPHER_CHUNK_BYTES = 512 * 1024;
    inline constexpr std::size_t MAX_CIPHER_PACKET_BYTES = MAX_ATTACHMENT_BYTES + CIPHER_CHUNK_BYTES;
    inline constexpr std::size_t MAX_CIPHER_CHUNKS = (MAX_CIPHER_PACKET_BYTES + CIPHER_CHUNK_BYTES - 1) / CIPHER_CHUNK_BYTES;

    inline constexpr std::size_t CHAT_DH_PUBLIC_KEY_BYTES = 256;
    inline constexpr unsigned CHAT_DH_GENERATOR = 2;
    extern const char CHAT_DH_PRIME[];

    inline constexpr std::string_view AUTH_METADATA_KEY = "authorization";
    inline constexpr std::string_view AUTH_BEARER_PREFIX = "Bearer ";

    // --- Хелперы авторизации (для клиента и middlewares сервера) ---
    [[nodiscard]] auto MakeBearerHeader(std::string_view token) -> std::string;
    [[nodiscard]] auto ExtractBearerToken(std::string_view header_value) -> std::optional<std::string_view>;

    // --- Общая валидация ввода (используется и на сервере, и в клиенте) ---
    auto IsValidUUID(
        std::string_view value
    ) -> bool;
    [[nodiscard]] auto IsValidLogin(std::string_view login) -> bool;
    [[nodiscard]] auto IsValidPassword(std::string_view password) -> bool;
    [[nodiscard]] auto IsValidCipherSettings(const v1::CipherSettings &cipher) -> bool;

    // --- Крипто-метаданные уровня контракта (без зависимости от libs/core!) ---
    // Бросает std::invalid_argument при невалидных настройках
    [[nodiscard]] auto ExpectedIvSize(const v1::CipherSettings &cipher) -> std::size_t;

    // Удобное форматирование для QML ("RC6 • CBC • PKCS7") и серверных логов
    [[nodiscard]] auto ToString(v1::CipherAlgorithm algorithm) -> std::string_view;
    [[nodiscard]] auto ToString(v1::CipherMode mode) -> std::string_view;
    [[nodiscard]] auto ToString(v1::PaddingMode padding) -> std::string_view;
    [[nodiscard]] auto FormatCipherSummary(const v1::CipherSettings &cipher) -> std::string;

} // namespace krypton::api

#endif //KRYPTON_API_PROTOCOL_H
