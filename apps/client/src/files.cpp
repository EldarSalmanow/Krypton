#include <krypton/client/files.h>

#include <krypton/api/transfer.h>

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>


namespace krypton::client {

    auto ReadFileMessage(const QUrl &file, std::stop_token stop) -> Message {
        QFile input(file.toLocalFile());
        if (!input.open(QIODevice::ReadOnly)) {
            throw std::runtime_error(input.errorString().toStdString());
        }
        const auto size = input.size();
        if (size < 0 || size > static_cast<qint64>(api::MAX_FILE_SIZE)) {
            throw std::runtime_error("Файл больше 64 МиБ");
        }
        QByteArray data;
        data.reserve(size);
        while (!input.atEnd()) {
            if (stop.stop_requested()) {
                throw std::runtime_error("Передача отменена");
            }
            const auto chunk = input.read(api::FRAGMENT_SIZE);
            if (input.error() != QFile::NoError || (chunk.isEmpty() && !input.atEnd())) {
                throw std::runtime_error(input.errorString().toStdString());
            }
            data += chunk;
            if (data.size() > static_cast<qsizetype>(api::MAX_FILE_SIZE)) {
                throw std::runtime_error("Файл больше 64 МиБ");
            }
        }
        return {QFileInfo(input).fileName(), std::move(data)};
    }

    auto MakePreview(const Message &message) -> QByteArray {
        if (!message.IsFile()) {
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

} // namespace krypton::client
