#include <krypton/api/transfer.h>
#include <krypton/api/validation.h>


namespace krypton::api {

    Transfer::Transfer() = default;

    Transfer::~Transfer() = default;

    auto Transfer::IsComplete() const noexcept -> bool {
        return total_ != 0 && processed_ == total_;
    }

    auto Transfer::Progress() const noexcept -> double {
        if (total_ == 0) {
            return 0.0;
        }

        return static_cast<double>(processed_) / total_;
    }

    auto Transfer::Total() const noexcept -> std::uint32_t {
        return total_;
    }

    auto Transfer::Processed() const noexcept -> std::uint32_t {
        return processed_;
    }

    auto Transfer::ChatId() const noexcept -> const std::string & {
        return chat_id_;
    }

    auto Transfer::Id() const noexcept -> const std::string & {
        return transfer_id_;
    }

    auto Transfer::Initialize(
        std::string chat_id,
        std::string transfer_id,
        std::uint32_t total
    ) -> void {
        if (!IsValidUUID(chat_id) || !IsValidUUID(transfer_id)) {
            throw std::invalid_argument("Invalid chat or transfer ID");
        }

        if (total == 0 || total > MAX_FRAGMENTS) {
            throw std::invalid_argument("Invalid fragment count");
        }

        chat_id_ = std::move(chat_id);
        transfer_id_ = std::move(transfer_id);
        total_ = total;
    }

    auto Transfer::Advance() -> void {
        ++processed_;
    }

    TransferWriter::TransferWriter(
        std::string chat_id,
        std::string transfer_id,
        const EncryptedData &data
    ) : data_(data) {
        const auto size = data_.data.size();

        if (size == 0 || size > MAX_DATA_SIZE) {
            throw std::invalid_argument("Invalid encrypted data size");
        }

        const auto count = (size + FRAGMENT_SIZE - 1) / FRAGMENT_SIZE;

        Initialize(std::move(chat_id), std::move(transfer_id), static_cast<std::uint32_t>(count));
    }

    auto TransferWriter::Next(
        v1::Fragment &fragment
    ) -> bool {
        if (IsComplete()) {
            return false;
        }

        const auto offset = Processed() * FRAGMENT_SIZE;
        const auto size = std::min(FRAGMENT_SIZE, data_.data.size() - offset);

        fragment.Clear();
        fragment.set_chat_id(ChatId());
        fragment.set_transfer_id(Id());
        fragment.set_index(Processed());
        fragment.set_count(Total());

        if (Processed() == 0 && !data_.iv.empty()) {
            fragment.set_iv(data_.iv.data(), data_.iv.size());
        }

        fragment.set_data(data_.data.data() + offset, size);

        Advance();

        return true;
    }

    TransferReader::TransferReader(
        std::size_t iv_size
    ) : iv_size_(iv_size) {}

    auto TransferReader::Read(
        const v1::Fragment &fragment
    ) -> void {
        if (fragment.type() != v1::DATA) {
            throw std::invalid_argument("Expected a data fragment");
        }

        if (IsComplete() || fragment.index() != Processed()) {
            throw std::invalid_argument("Unexpected fragment index");
        }

        const auto size = fragment.data().size();
        const auto last = fragment.index() + 1 == fragment.count();

        if (size == 0 || size > FRAGMENT_SIZE || (!last && size != FRAGMENT_SIZE)) {
            throw std::invalid_argument("Invalid fragment size");
        }

        if (Processed() * FRAGMENT_SIZE + size > MAX_DATA_SIZE) {
            throw std::invalid_argument("Encrypted data exceeds the size limit");
        }

        if (Processed() == 0) {
            if (fragment.iv().size() != iv_size_) {
                throw std::invalid_argument("Invalid IV size");
            }

            Initialize(fragment.chat_id(), fragment.transfer_id(), fragment.count());
        } else {
            if (fragment.chat_id() != ChatId() || fragment.transfer_id() != Id() || fragment.count() != Total()) {
                throw std::invalid_argument("Fragment belongs to a different transfer");
            }

            if (!fragment.iv().empty()) {
                throw std::invalid_argument("Only the first fragment can contain an IV");
            }
        }

        Advance();
    }

    auto TransferReader::Read(
        const v1::Fragment &fragment,
        EncryptedData &result
    ) -> void {
        Read(fragment);

        if (fragment.index() == 0) {
            result.iv.assign(fragment.iv().begin(), fragment.iv().end());
            result.data.clear();
            result.data.reserve(Total() == 1 ? fragment.data().size() : Total() * FRAGMENT_SIZE);
        }

        const auto &bytes = fragment.data();

        result.data.insert(result.data.end(), bytes.begin(), bytes.end());
    }

} // namespace krypton::api
