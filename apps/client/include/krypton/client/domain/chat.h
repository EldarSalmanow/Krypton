#ifndef KRYPTON_CLIENT_CHAT_H
#define KRYPTON_CLIENT_CHAT_H

#include <krypton/client/domain/key_exchange.h>

#include <chat.pb.h>

#include <optional>


namespace krypton::client {

    struct ChatSummary {
        api::v1::Chat info;
        bool ready;
    };

    class Chat {
    public:
        explicit Chat(
            api::v1::Chat info
        );

    public:
        auto Id() const -> const std::string &;

        auto Info() const -> const api::v1::Chat &;

        auto IsConnected() const -> bool;

        auto IsReady() const -> bool;

        auto Summary() const -> ChatSummary;

        auto Key() const -> SessionKeyPtr;

    public:
        auto Update(
            const api::v1::Chat &info
        ) -> void;

        auto Join() -> void;

        auto Leave() -> void;

        auto ResetKeys() -> void;

        auto Exchange() -> Result<KeyExchange *>;

    private:
        api::v1::Chat info_;
        std::optional<KeyExchange> exchange_;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_CHAT_H
