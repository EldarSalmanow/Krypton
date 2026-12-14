#include <krypton/client/crypto.h>

#include <krypton/api/cipher.h>
#include <krypton/core/bytes.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <QFileInfo>

#include <algorithm>
#include <limits>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>


namespace krypton::client {

    namespace {

        constexpr auto LENGTH_BYTES = sizeof(std::uint32_t);
        constexpr auto HEADER_BYTES = 2 * LENGTH_BYTES;

        auto Algorithm(wire::CipherAlgorithm algorithm) -> core::CipherAlgorithm {
            switch (algorithm) {
                case wire::CIPHER_ALGORITHM_MACGUFFIN: return core::CipherAlgorithm::MacGuffin;
                case wire::CIPHER_ALGORITHM_RC6: return core::CipherAlgorithm::RC6;
                default: throw std::invalid_argument("Неизвестный алгоритм");
            }
        }

        auto Mode(wire::CipherMode mode) -> core::CipherMode {
            switch (mode) {
                case wire::CIPHER_MODE_ECB: return core::CipherMode::ECB;
                case wire::CIPHER_MODE_CBC: return core::CipherMode::CBC;
                case wire::CIPHER_MODE_PCBC: return core::CipherMode::PCBC;
                case wire::CIPHER_MODE_CFB: return core::CipherMode::CFB;
                case wire::CIPHER_MODE_OFB: return core::CipherMode::OFB;
                case wire::CIPHER_MODE_CTR: return core::CipherMode::CTR;
                case wire::CIPHER_MODE_RANDOM_DELTA: return core::CipherMode::RandomDelta;
                default: throw std::invalid_argument("Неизвестный режим шифрования");
            }
        }

        auto Padding(wire::PaddingMode padding) -> core::PaddingMode {
            switch (padding) {
                case wire::PADDING_MODE_ANSI_X923: return core::PaddingMode::ANSI_X923;
                case wire::PADDING_MODE_ISO_10126: return core::PaddingMode::ISO_10126;
                case wire::PADDING_MODE_PKCS7: return core::PaddingMode::PKCS7;
                case wire::PADDING_MODE_ZEROS: return core::PaddingMode::Zeros;
                default: throw std::invalid_argument("Неизвестная набивка");
            }
        }

        auto Settings(const wire::CipherSettings &cipher) -> core::CipherSettings {
            return {Algorithm(cipher.algorithm()), Mode(cipher.mode()), Padding(cipher.padding())};
        }

        // Длины нужны и для файлов с нулевыми байтами в конце при набивке Zeros.
        auto Serialize(const Message &message) -> std::vector<std::uint8_t> {
            const auto name = message.name.toUtf8();
            const auto &data = message.data;
            constexpr auto MAX_LENGTH = std::numeric_limits<std::uint32_t>::max();
            if (name.size() > MAX_LENGTH || data.size() > api::MAX_FILE_SIZE ||
                HEADER_BYTES + name.size() + data.size() > api::MAX_DATA_SIZE) {
                throw std::invalid_argument("Сообщение слишком большое");
            }

            std::vector<std::uint8_t> payload;
            payload.reserve(HEADER_BYTES + name.size() + data.size());
            payload.resize(HEADER_BYTES);
            core::StoreLittleEndian(static_cast<std::uint32_t>(name.size()), std::span(payload).first(LENGTH_BYTES));
            core::StoreLittleEndian(static_cast<std::uint32_t>(data.size()), std::span(payload).subspan(LENGTH_BYTES));
            payload.insert(payload.end(), name.begin(), name.end());
            payload.insert(payload.end(), data.begin(), data.end());

            return payload;
        }

        auto Deserialize(const std::vector<std::uint8_t> &plaintext) -> Message {
            const auto bytes = std::span(plaintext);
            if (bytes.size() < HEADER_BYTES) {
                throw std::invalid_argument("Неверный заголовок сообщения");
            }
            const auto name_size = core::LoadLittleEndian<std::uint32_t>(bytes.first(LENGTH_BYTES));
            const auto data_size = core::LoadLittleEndian<std::uint32_t>(bytes.subspan(LENGTH_BYTES, LENGTH_BYTES));
            const auto body = bytes.subspan(HEADER_BYTES);
            if (name_size > body.size() || data_size > api::MAX_FILE_SIZE || data_size > body.size() - name_size) {
                throw std::invalid_argument("Неверная длина сообщения");
            }
            if (!std::ranges::all_of(body.subspan(name_size + std::size_t(data_size)), [](auto byte) { return byte == 0; })) {
                throw std::invalid_argument("Неверная набивка сообщения");
            }

            const auto *name = reinterpret_cast<const char *>(body.data());
            return {
                QFileInfo(QString::fromUtf8(name, name_size)).fileName(),
                QByteArray(name + name_size, data_size)
            };
        }

    } // namespace

    auto Crypto::Encrypt(
        const Message &message,
        const wire::CipherSettings &settings,
        const SessionKey &session,
        const Progress &progress,
        std::stop_token stop
    ) -> api::EncryptedData {
        core::CipherParams params;
        params.iv.resize(api::IvSize(settings));
        params.delta = session.delta;
        core::FillRandomBytes(params.iv);

        auto context = core::CipherFactory::Create(Settings(settings), session.key, params);

        return {std::move(params.iv), context.Encrypt(Serialize(message), progress, stop)};
    }

    auto Crypto::Decrypt(
        api::EncryptedData encrypted,
        const wire::CipherSettings &settings,
        const SessionKey &session,
        const Progress &progress,
        std::stop_token stop
    ) -> Message {
        const core::CipherParams params{std::move(encrypted.iv), session.delta};
        auto context = core::CipherFactory::Create(Settings(settings), session.key, params);

        return Deserialize(context.Decrypt(std::move(encrypted.data), progress, stop));
    }

} // namespace krypton::client
