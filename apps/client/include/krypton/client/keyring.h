#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace krypton::client {

    class Keyring {
    public:
        using Key = std::shared_ptr<const std::vector<std::uint8_t>>;

        Keyring();
        ~Keyring();

        auto Offer(const std::string &chat) -> std::optional<std::string>;
        auto Sent(const std::string &chat, const std::string &offer, bool accepted) -> bool;
        auto Receive(const std::string &chat, const std::string &peer) -> bool;
        auto Find(const std::string &chat) const -> Key;
        auto Forget(const std::string &chat) -> void;
        auto Clear() -> void;

    private:
        enum class State { Idle, Sending, Retry, Sent };

        struct Exchange;
        auto Get(const std::string &chat) -> Exchange &;

        std::map<std::string, std::unique_ptr<Exchange>> chats_;
    };

}
