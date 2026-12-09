#ifndef KRYPTON_GRPC_GATEWAY_H
#define KRYPTON_GRPC_GATEWAY_H

#include "auth.pb.h"
#include "chat.pb.h"
#include "contacts.pb.h"

#include <krypton/api/chat.h>

#include <functional>
#include <memory>
#include <stop_token>
#include <variant>

namespace grpc { class ClientContext; class Status; }


namespace krypton::client {
    namespace wire = api::v1;

    using StreamEvent = std::variant<std::monostate, wire::ServerEvent, std::string>;

    class GrpcGateway {
    public:
        explicit GrpcGateway(
            const std::string &address
        );

        ~GrpcGateway();

        auto Authenticate(
            const std::string &login,
            const std::string &password,
            bool registration
        ) -> wire::AuthResponse;
        auto Logout() -> void;
        auto Contacts() -> wire::ContactsSnapshotResponse;
        auto RequestContact(const std::string &login) -> void;
        auto Respond(const std::string &id, bool accept) -> void;
        auto RemoveContact(const std::string &id) -> void;
        auto Chats() -> wire::ActiveChatsResponse;
        auto CreateChat(const wire::CreateChatRequest &request) -> wire::ChatSessionInfo;
        auto JoinChat(const std::string &id) -> void;
        auto LeaveChat(const std::string &id, bool both) -> void;
        auto CloseChat(const std::string &id) -> void;
        auto SendPublicKey(const std::string &id, const std::string &public_key) -> bool;

        auto StartStream(std::function<void(std::stop_token, StreamEvent)> receive) -> void;
        auto StopStream() -> void;

        auto Upload(
            std::stop_token stop,
            const std::string &chat_id,
            const std::string &transfer_id,
            const api::CipherPacket &packet,
            const std::function<void(double)> &progress
        ) -> bool;

    private:
        template<typename Response, typename Stub, typename Request>
        auto Call(Stub &stub, grpc::Status (Stub::*method)(grpc::ClientContext *, const Request &, Response *),
                  const Request &request) const -> Response;
        auto Authorize(grpc::ClientContext &context) const -> void;
        auto Deadline(grpc::ClientContext &context) const -> void;

        struct State;
        std::unique_ptr<State> state_;
    };
} // namespace krypton::client

#endif //KRYPTON_GRPC_GATEWAY_H
