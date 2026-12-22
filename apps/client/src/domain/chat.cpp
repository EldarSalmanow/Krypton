#include <krypton/client/domain/chat.h>

#include <cassert>


namespace krypton::client {

    Chat::Chat(
        api::v1::Chat info
    ) : info_(std::move(info)) {}

    auto Chat::Id() const -> const std::string & {
        return info_.id();
    }

    auto Chat::Info() const -> const api::v1::Chat & {
        return info_;
    }

    auto Chat::IsConnected() const -> bool {
        return info_.connected();
    }

    auto Chat::IsReady() const -> bool {
        return IsConnected() && Key();
    }

    auto Chat::Summary() const -> ChatSummary {
        return {
            .info = info_,
            .ready = IsReady()
        };
    }

    auto Chat::Key() const -> SessionKeyPtr {
        return exchange_ ? exchange_->Key() : nullptr;
    }

    auto Chat::Update(
        const api::v1::Chat &info
    ) -> void {
        assert(Id() == info.id());

        info_ = info;

        if (!IsConnected()) {
            ResetKeys();
        }
    }

    auto Chat::Join() -> void {
        info_.set_connected(true);
    }

    auto Chat::Leave() -> void {
        info_.set_connected(false);
        ResetKeys();
    }

    auto Chat::ResetKeys() -> void {
        exchange_.reset();
    }

    auto Chat::Exchange() -> Result<KeyExchange *> {
        if (!IsConnected()) {
            return Fail(ErrorCode::NotReady, "Чат отключён");
        }

        if (exchange_) {
            return &*exchange_;
        }

        return TryInvoke([this] {
            return &exchange_.emplace();
        });
    }

} // namespace krypton::client
