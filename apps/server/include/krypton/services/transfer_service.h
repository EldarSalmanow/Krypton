#ifndef KRYPTON_SERVER_TRANSFER_SERVICE_H
#define KRYPTON_SERVER_TRANSFER_SERVICE_H

#include <krypton/messaging/broker.h>
#include <krypton/repositories/chat_repository.h>

#include <transfer.pb.h>

#include <functional>
#include <memory>


namespace krypton::server::services {

    class TransferService {
    public:
        using FragmentReader = std::function<bool(api::v1::Fragment &)>;
        using FragmentWriter = std::function<bool(const api::v1::Fragment &)>;
        using SessionChecker = std::function<void(bool has_data)>;

    public:
        TransferService(
            std::shared_ptr<repositories::ChatRepository> chats,
            std::shared_ptr<messaging::IMessageBroker> broker
        );

    public:
        auto Upload(
            const Session &session,
            const FragmentReader &read
        ) -> void;

        auto Receive(
            const Session &session,
            const std::function<void()> &on_ready,
            const SessionChecker &check_session,
            const FragmentWriter &write
        ) -> void;

    private:
        auto VerifyConnections(
            const User &user,
            const ChatRoom &room
        ) const -> void;

        auto CanDeliver(
            const User &user,
            const std::string &chat_id,
            const std::string &connection_id
        ) const -> bool;

    private:
        std::shared_ptr<repositories::ChatRepository> chats_;
        std::shared_ptr<messaging::IMessageBroker> broker_;
    };

} // namespace krypton::server::services

#endif //KRYPTON_SERVER_TRANSFER_SERVICE_H
