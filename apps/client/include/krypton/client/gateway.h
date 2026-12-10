#pragma once

#include <krypton/api/transfer.h>

#include <auth.pb.h>
#include <chat.pb.h>
#include <contacts.pb.h>

#include <functional>
#include <memory>
#include <stop_token>
#include <variant>

namespace grpc {
    class ClientContext;
    class Status;
}

namespace krypton::client {

    namespace wire = api::v1;

    class Gateway {
    public:
        using Event = std::variant<std::monostate, wire::ServerEvent, std::string>;
        using Listener = std::function<void(std::stop_token, Event)>;

        explicit Gateway(const std::string &address);
        ~Gateway();

        auto Login(const std::string &login, const std::string &password, bool registration) -> wire::AuthResponse;
        auto Logout() -> void;
        auto Contacts() -> wire::ListContactsResponse;
        auto Invite(const std::string &login) -> void;
        auto Respond(const std::string &id, bool accept) -> void;
        auto DeleteContact(const std::string &user) -> void;
        auto Chats() -> wire::ListChatsResponse;
        auto Create(const std::string &user, const wire::CipherSettings &cipher) -> wire::Chat;
        auto Join(const std::string &chat) -> void;
        auto Leave(const std::string &chat, bool both) -> void;
        auto DeleteChat(const std::string &chat) -> void;
        auto SendKey(const std::string &chat, const std::string &key) -> bool;
        auto Upload(const std::string &chat, const std::string &id, const api::CipherPacket &packet,
                    const std::function<void(double)> &progress, std::stop_token stop) -> void;
        auto Listen(Listener listener) -> void;
        auto Stop() -> void;

    private:
        template<typename Stub, typename Request, typename Response>
        auto Call(Stub &stub, grpc::Status (Stub::*method)(grpc::ClientContext *, const Request &, Response *),
                  const Request &request) -> Response;

        auto Authorize(grpc::ClientContext &context) const -> void;
        auto Prepare(grpc::ClientContext &context) const -> void;

        struct Connection;
        std::unique_ptr<Connection> connection_;
    };

}
