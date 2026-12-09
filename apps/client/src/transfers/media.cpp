#include <krypton/client/transfers/media.h>

#include <krypton/api/chat.h>

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

#include <algorithm>
#include <stdexcept>

namespace krypton::client {
    namespace {
        auto Preview(const QByteArray &data) -> QByteArray {
            QBuffer input;
            input.setData(data);
            input.open(QIODevice::ReadOnly);
            QImageReader reader(&input);
            const auto size = reader.size();
            if (!size.isValid()) {
                return {};
            }
            reader.setScaledSize(size.scaled(400, 240, Qt::KeepAspectRatio).boundedTo(size));
            const auto image = reader.read();
            QByteArray preview;
            QBuffer output(&preview);
            output.open(QIODevice::WriteOnly);
            if (!image.isNull()) {
                image.save(&output, "PNG");
            }
            return preview;
        }
    }

    auto ReadAttachment(const QUrl &url, std::stop_token stop) -> Message {
        QFile file(url.toLocalFile());
        if (!file.open(QIODevice::ReadOnly)) {
            throw std::runtime_error("Cannot open the attachment");
        }
        constexpr auto LIMIT = static_cast<qsizetype>(api::MAX_ATTACHMENT_BYTES);
        if (file.size() > LIMIT) {
            throw std::runtime_error("Attachment exceeds 64 MiB");
        }
        QByteArray data;
        data.reserve(file.size());
        while (!file.atEnd() && !stop.stop_requested() && data.size() <= LIMIT) {
            const auto chunk = file.read(std::min<qsizetype>(api::CIPHER_CHUNK_BYTES, LIMIT + 1 - data.size()));
            if (chunk.isEmpty()) {
                break;
            }
            data.append(chunk);
        }
        if (stop.stop_requested()) {
            throw std::runtime_error("Operation cancelled");
        }
        if (file.error() != QFileDevice::NoError || data.size() > LIMIT) {
            throw std::runtime_error("Cannot read the attachment");
        }
        return {QFileInfo(file).fileName(), data, Preview(data)};
    }

    auto ReadMessage(core::PayloadView payload) -> Message {
        QByteArray data(reinterpret_cast<const char *>(payload.data.data()), payload.data.size());
        if (payload.name.empty()) {
            return {{}, std::move(data), {}};
        }
        const auto name = QFileInfo(QString::fromUtf8(payload.name.data(), payload.name.size())).fileName();
        if (name.isEmpty()) {
            throw std::runtime_error("Invalid attachment name");
        }
        return {name, data, Preview(data)};
    }
}
