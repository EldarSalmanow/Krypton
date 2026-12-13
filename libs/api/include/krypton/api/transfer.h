#ifndef KRYPTON_API_TRANSFER_H
#define KRYPTON_API_TRANSFER_H

#include <transfer.pb.h>

#include <string>
#include <vector>


namespace krypton::api {

    inline constexpr std::size_t MAX_FILE_SIZE = 64 * 1024 * 1024;
    inline constexpr std::size_t FRAGMENT_SIZE = 512 * 1024;
    inline constexpr std::size_t MAX_DATA_SIZE = MAX_FILE_SIZE + FRAGMENT_SIZE;
    inline constexpr std::size_t MAX_FRAGMENTS = (MAX_DATA_SIZE + FRAGMENT_SIZE - 1) / FRAGMENT_SIZE;

    struct EncryptedData {
        std::vector<std::uint8_t> iv;
        std::vector<std::uint8_t> data;
    };

    class Transfer {
    protected:
        Transfer();

    protected:
        ~Transfer();

    public:
        auto IsComplete() const noexcept -> bool;

        auto Progress() const noexcept -> double;

        auto Total() const noexcept -> std::uint32_t;

        auto Processed() const noexcept -> std::uint32_t;

        auto ChatId() const noexcept -> const std::string &;

        auto Id() const noexcept -> const std::string &;

    protected:
        auto Initialize(
            std::string chat_id,
            std::string transfer_id,
            std::uint32_t total
        ) -> void;

        auto Advance() -> void;

    private:
        std::string chat_id_;
        std::string transfer_id_;
        std::uint32_t total_ = 0;
        std::uint32_t processed_ = 0;
    };

    class TransferWriter : public Transfer {
    public:
        TransferWriter(
            std::string chat_id,
            std::string transfer_id,
            const EncryptedData &data
        );

        TransferWriter(
            std::string chat_id,
            std::string transfer_data,
            const EncryptedData &&data
        ) = delete;

    public:
        auto Next(
            v1::Fragment &fragment
        ) -> bool;

    private:
        const EncryptedData &data_;
    };

    class TransferReader : public Transfer {
    public:
        explicit TransferReader(
            std::size_t iv_size
        );

    public:
        auto Read(
            const v1::Fragment &fragment
        ) -> void;

        auto Read(
            const v1::Fragment &fragment,
            EncryptedData &result
        ) -> void;

    private:
        std::size_t iv_size_;
    };

} // namespace krypton::api

#endif //KRYPTON_API_TRANSFER_H
