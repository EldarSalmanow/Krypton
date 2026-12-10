#include <krypton/client/codec.h>

#include <krypton/api/protocol.h>
#include <krypton/core/protocols/payload_codec.h>
#include <krypton/core/symmetric/cipher_factory.h>

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

#include <stdexcept>

namespace krypton::client {

    namespace {
        namespace wire = api::v1;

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
    }

    auto Codec::Read(const QUrl &file, std::stop_token stop) -> Message {
        QFile input(file.toLocalFile());
        if (!input.open(QIODevice::ReadOnly)) {
            throw std::runtime_error(input.errorString().toStdString());
        }
        const auto size = input.size();
        if (size > static_cast<qint64>(api::MAX_ATTACHMENT_BYTES)) {
            throw std::runtime_error("Файл больше 64 МиБ");
        }
        QByteArray data;
        data.reserve(size);
        while (!input.atEnd()) {
            if (stop.stop_requested()) {
                throw std::runtime_error("Передача отменена");
            }
            const auto chunk = input.read(api::CIPHER_CHUNK_BYTES);
            if (input.error() != QFile::NoError) {
                throw std::runtime_error(input.errorString().toStdString());
            }
            data += chunk;
            if (data.size() > static_cast<qsizetype>(api::MAX_ATTACHMENT_BYTES)) {
                throw std::runtime_error("Файл больше 64 МиБ");
            }
        }
        return {QFileInfo(input).fileName(), std::move(data)};
    }

    auto Codec::Preview(const Message &message) -> QByteArray {
        if (message.name.isEmpty()) {
            return {};
        }
        QBuffer source;
        source.setData(message.data);
        source.open(QIODevice::ReadOnly);
        QImageReader reader(&source);
        reader.setAutoTransform(true);
        const auto size = reader.size();
        if (!size.isValid()) {
            return {};
        }
        if (size.width() > 360 || size.height() > 240) {
            reader.setScaledSize(size.scaled(360, 240, Qt::KeepAspectRatio));
        }
        QByteArray png;
        QBuffer output(&png);
        output.open(QIODevice::WriteOnly);
        if (!reader.read().save(&output, "PNG")) {
            return {};
        }
        return png;
    }

    auto Codec::Encrypt(const Message &message, const api::v1::CipherSettings &settings,
                        std::span<const std::uint8_t> key, const Progress &progress,
                        std::stop_token stop) -> api::CipherPacket {
        const auto cipher = Settings(settings);
        auto iv = core::CipherFactory::RandomIv(cipher);
        auto context = core::CipherFactory::Create(cipher, key, iv);
        const auto name = message.name.toUtf8();
        const auto data = std::span(reinterpret_cast<const std::uint8_t *>(message.data.constData()),
                                    static_cast<std::size_t>(message.data.size()));
        auto payload = core::EncodePayload({{name.constData(), static_cast<std::size_t>(name.size())}, data});
        auto encrypted = context.Encrypt(std::move(payload), progress, stop);
        return {std::move(iv), std::move(encrypted)};
    }

    auto Codec::Decrypt(api::CipherPacket packet, const api::v1::CipherSettings &settings,
                        std::span<const std::uint8_t> key, const Progress &progress,
                        std::stop_token stop) -> Message {
        auto context = core::CipherFactory::Create(Settings(settings), key, packet.iv);
        const auto data = context.Decrypt(std::move(packet.ciphertext), progress, stop);
        const auto payload = core::DecodePayload(data);
        return {
            QFileInfo(QString::fromUtf8(payload.name.data(), static_cast<qsizetype>(payload.name.size()))).fileName(),
            QByteArray(reinterpret_cast<const char *>(payload.data.data()), static_cast<qsizetype>(payload.data.size()))
        };
    }

}
