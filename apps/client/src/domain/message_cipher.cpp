#include <krypton/client/domain/message_cipher.h>

#include <krypton/api/cipher.h>
#include <krypton/core/bytes.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <stdexcept>
#include <utility>


namespace krypton::client {

    namespace {

        auto ToCipherSettings(
            const api::v1::CipherSettings &cipher
        ) -> core::CipherSettings {
            core::CipherSettings settings{};

            switch (cipher.algorithm()) {
                case api::v1::CIPHER_ALGORITHM_MACGUFFIN: settings.algorithm = core::CipherAlgorithm::MacGuffin; break;
                case api::v1::CIPHER_ALGORITHM_RC6: settings.algorithm = core::CipherAlgorithm::RC6; break;
                default: throw std::invalid_argument("Неизвестный алгоритм");
            }

            switch (cipher.mode()) {
                case api::v1::CIPHER_MODE_ECB: settings.mode = core::CipherMode::ECB; break;
                case api::v1::CIPHER_MODE_CBC: settings.mode = core::CipherMode::CBC; break;
                case api::v1::CIPHER_MODE_PCBC: settings.mode = core::CipherMode::PCBC; break;
                case api::v1::CIPHER_MODE_CFB: settings.mode = core::CipherMode::CFB; break;
                case api::v1::CIPHER_MODE_OFB: settings.mode = core::CipherMode::OFB; break;
                case api::v1::CIPHER_MODE_CTR: settings.mode = core::CipherMode::CTR; break;
                case api::v1::CIPHER_MODE_RANDOM_DELTA: settings.mode = core::CipherMode::RandomDelta; break;
                default: throw std::invalid_argument("Неизвестный режим шифрования");
            }

            switch (cipher.padding()) {
                case api::v1::PADDING_MODE_ANSI_X923: settings.padding = core::PaddingMode::ANSI_X923; break;
                case api::v1::PADDING_MODE_ISO_10126: settings.padding = core::PaddingMode::ISO_10126; break;
                case api::v1::PADDING_MODE_PKCS7: settings.padding = core::PaddingMode::PKCS7; break;
                case api::v1::PADDING_MODE_ZEROS: settings.padding = core::PaddingMode::Zeros; break;
                default: throw std::invalid_argument("Неизвестная набивка");
            }

            return settings;
        }

    } // namespace

    MessageCipher::MessageCipher(
        api::v1::CipherSettings settings,
        SessionKeyPtr key
    ) : settings_(std::move(settings)),
        key_(std::move(key)) {}

    auto MessageCipher::Encrypt(
        const Message &message,
        const Progress &progress,
        std::stop_token stop
    ) const -> Result<api::EncryptedData> {
        if (!key_) {
            return Fail(ErrorCode::NotReady, "Сеансовый ключ ещё не согласован");
        }

        auto payload = message.Serialize();

        if (!payload) {
            return tl::make_unexpected(payload.error());
        }

        return TryInvoke([&] {
            core::CipherParams params;
            params.iv.resize(api::IvSize(settings_));
            params.delta = key_->Delta();
            core::FillRandomBytes(params.iv);

            auto context = core::CipherFactory::Create(ToCipherSettings(settings_), key_->Bytes(), params);
            auto data = context.Encrypt(std::move(*payload), progress, stop);

            return api::EncryptedData{std::move(params.iv), std::move(data)};
        }, stop);
    }

    auto MessageCipher::Decrypt(
        api::EncryptedData encrypted,
        const Progress &progress,
        std::stop_token stop
    ) const -> Result<Message> {
        if (!key_) {
            return Fail(ErrorCode::NotReady, "Сеансовый ключ ещё не согласован");
        }

        return TryInvoke([&] {
            const core::CipherParams params{std::move(encrypted.iv), key_->Delta()};
            auto context = core::CipherFactory::Create(ToCipherSettings(settings_), key_->Bytes(), params);

            return context.Decrypt(std::move(encrypted.data), progress, stop);
        }, stop).and_then([&] (const auto &data) {
            const auto mode = settings_.mode();
            const bool padded = mode == api::v1::CIPHER_MODE_ECB || mode == api::v1::CIPHER_MODE_CBC ||
                                mode == api::v1::CIPHER_MODE_PCBC;
            const bool zeros = padded && settings_.padding() == api::v1::PADDING_MODE_ZEROS;
            const auto size = settings_.algorithm() == api::v1::CIPHER_ALGORITHM_RC6 ? 16 : 8;

            return Message::Deserialize(data, zeros ? size : 0);
        });
    }

} // namespace krypton::client
