#ifndef KRYPTON_CLIENT_MESSAGE_H
#define KRYPTON_CLIENT_MESSAGE_H

#include <krypton/client/utils/result.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>


namespace krypton::client {

    class Message {
    private:
        Message(
            std::string name,
            std::vector<std::uint8_t> data
        );

    public:
        static auto FromText(
            std::string_view text
        ) -> Message;

        static auto FromFile(
            std::string name,
            std::vector<std::uint8_t> data
        ) -> Result<Message>;

        static auto Deserialize(
            std::span<const std::uint8_t> bytes,
            std::size_t block_size = 0
        ) -> Result<Message>;

    public:
        auto Serialize() const -> Result<std::vector<std::uint8_t>>;

        auto IsFile() const -> bool;

        auto Name() const -> const std::string &;

        auto Data() const -> const std::vector<std::uint8_t> &;

        auto Preview() const -> const std::vector<std::uint8_t> &;

        auto GeneratePreview() -> void;

    private:
        std::string name_;
        std::vector<std::uint8_t> data_;
        std::vector<std::uint8_t> preview_;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_MESSAGE_H
