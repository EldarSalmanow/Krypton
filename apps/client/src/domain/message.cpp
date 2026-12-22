#include <krypton/client/domain/message.h>

#include <krypton/api/transfer.h>
#include <krypton/core/bytes.h>

#include <QBuffer>
#include <QImageReader>

#include <algorithm>
#include <limits>


namespace krypton::client {

    namespace {

        constexpr auto LENGTH_BYTES = sizeof(std::uint32_t);
        constexpr auto HEADER_BYTES = 2 * LENGTH_BYTES;

    } // namespace

    Message::Message(
        std::string name,
        std::vector<std::uint8_t> data
    ) : name_(std::move(name)),
        data_(std::move(data)) {}

    auto Message::FromText(
        std::string_view text
    ) -> Message {
        return Message({}, std::vector<std::uint8_t>(text.begin(), text.end()));
    }

    auto Message::FromFile(
        std::string name,
        std::vector<std::uint8_t> data
    ) -> Result<Message> {
        if (name.empty() || name == "." || name == ".." ||
            name.find_first_of("/\\:") != std::string::npos || name.find('\0') != std::string::npos) {
            return Fail(ErrorCode::InvalidArgument, "Некорректное имя файла");
        }

        return Message(std::move(name), std::move(data));
    }

    // Длины нужны и для файлов с нулевыми байтами в конце при набивке Zeros.
    auto Message::Serialize() const -> Result<std::vector<std::uint8_t>> {
        constexpr auto MAX_LENGTH = std::numeric_limits<std::uint32_t>::max();

        if (name_.size() > MAX_LENGTH || data_.size() > api::MAX_FILE_SIZE ||
            HEADER_BYTES + name_.size() + data_.size() > api::MAX_DATA_SIZE) {
            return Fail(ErrorCode::InvalidArgument, "Сообщение слишком большое");
        }

        std::vector<std::uint8_t> payload;
        payload.reserve(HEADER_BYTES + name_.size() + data_.size());
        payload.resize(HEADER_BYTES);
        core::StoreLittleEndian(static_cast<std::uint32_t>(name_.size()), std::span(payload).first(LENGTH_BYTES));
        core::StoreLittleEndian(static_cast<std::uint32_t>(data_.size()), std::span(payload).subspan(LENGTH_BYTES));
        payload.insert(payload.end(), name_.begin(), name_.end());
        payload.insert(payload.end(), data_.begin(), data_.end());

        return payload;
    }

    auto Message::Deserialize(
        std::span<const std::uint8_t> bytes,
        std::size_t block_size
    ) -> Result<Message> {
        if (bytes.size() < HEADER_BYTES) {
            return Fail(ErrorCode::InvalidArgument, "Неверный заголовок сообщения");
        }

        const auto name_size = core::LoadLittleEndian<std::uint32_t>(bytes.first(LENGTH_BYTES));
        const auto data_size = core::LoadLittleEndian<std::uint32_t>(bytes.subspan(LENGTH_BYTES, LENGTH_BYTES));
        const auto body = bytes.subspan(HEADER_BYTES);

        if (name_size > body.size() || data_size > api::MAX_FILE_SIZE || data_size > body.size() - name_size) {
            return Fail(ErrorCode::InvalidArgument, "Неверная длина сообщения");
        }

        const auto tail = body.subspan(name_size + std::size_t(data_size));
        const auto padding = block_size ? block_size - (bytes.size() - tail.size()) % block_size : 0;

        if (tail.size() != padding || !std::ranges::all_of(tail, [] (auto byte) { return byte == 0; })) {
            return Fail(ErrorCode::InvalidArgument, "Неверная набивка сообщения");
        }

        const auto *name = reinterpret_cast<const char *>(body.data());

        if (name_size == 0) {
            return Message::FromText({name, data_size});
        }

        return Message::FromFile(
            std::string(name, name_size),
            {body.begin() + name_size, body.begin() + name_size + data_size}
        );
    }

    auto Message::IsFile() const -> bool {
        return !name_.empty();
    }

    auto Message::Name() const -> const std::string & {
        return name_;
    }

    auto Message::Data() const -> const std::vector<std::uint8_t> & {
        return data_;
    }

    auto Message::Preview() const -> const std::vector<std::uint8_t> & {
        return preview_;
    }

    auto Message::GeneratePreview() -> void {
        if (!IsFile() || data_.empty()) {
            return;
        }

        QBuffer source;
        source.setData(QByteArray::fromRawData(reinterpret_cast<const char *>(data_.data()), data_.size()));
        source.open(QIODevice::ReadOnly);
        QImageReader reader(&source);
        reader.setAutoTransform(true);
        const auto size = reader.size();

        if (!size.isValid()) {
            return;
        }

        if (size.width() > 360 || size.height() > 240) {
            reader.setScaledSize(size.scaled(360, 240, Qt::KeepAspectRatio));
        }

        QByteArray png;
        QBuffer output(&png);
        output.open(QIODevice::WriteOnly);

        if (!reader.read().save(&output, "PNG")) {
            return;
        }

        preview_.assign(png.begin(), png.end());
    }

} // namespace krypton::client
