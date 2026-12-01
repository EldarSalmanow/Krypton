#ifndef KRYPTON_RPC_SERVER_H
#define KRYPTON_RPC_SERVER_H

#include <krypton/services/auth_service.h>
#include <krypton/services/chat_service.h>
#include <krypton/services/contact_service.h>

#include "auth.grpc.pb.h"
#include "chat.grpc.pb.h"
#include "contacts.grpc.pb.h"


namespace krypton::server::rpc {

    class Authorization {
    public:
        explicit Authorization(std::shared_ptr<services::AuthService> auth);

        auto Require(const grpc::ServerContext &context) const -> domain::Session;

    private:
        std::shared_ptr<services::AuthService> auth_;
    };

    class AuthEndpoint final : public api::v1::AuthService::Service {
    public:
        AuthEndpoint(std::shared_ptr<services::AuthService> auth, std::shared_ptr<Authorization> authorization);

        auto Register(grpc::ServerContext *, const api::v1::AuthRequest *, api::v1::AuthResponse *)
            -> grpc::Status override;
        auto Login(grpc::ServerContext *, const api::v1::AuthRequest *, api::v1::AuthResponse *)
            -> grpc::Status override;
        auto Logout(grpc::ServerContext *, const api::v1::Empty *, api::v1::Empty *)
            -> grpc::Status override;

    private:
        std::shared_ptr<services::AuthService> auth_;
        std::shared_ptr<Authorization> authorization_;
    };

    class ContactEndpoint final : public api::v1::ContactService::Service {
    public:
        ContactEndpoint(std::shared_ptr<services::ContactService> contacts, std::shared_ptr<Authorization> authorization);

        auto SendContactRequest(grpc::ServerContext *, const api::v1::ContactTargetRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto RespondContactRequest(grpc::ServerContext *, const api::v1::RespondRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto RemoveContact(grpc::ServerContext *, const api::v1::ContactTargetRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto GetContactsSnapshot(grpc::ServerContext *, const api::v1::Empty *, api::v1::ContactsSnapshotResponse *)
            -> grpc::Status override;

    private:
        std::shared_ptr<services::ContactService> contacts_;
        std::shared_ptr<Authorization> authorization_;
    };

    class ChatEndpoint final : public api::v1::ChatService::Service {
    public:
        ChatEndpoint(std::shared_ptr<services::ChatService> chats, std::shared_ptr<Authorization> authorization);

        auto CreateChat(grpc::ServerContext *, const api::v1::CreateChatRequest *, api::v1::ChatSessionInfo *)
            -> grpc::Status override;
        auto CloseChat(grpc::ServerContext *, const api::v1::ChatIdRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto JoinChat(grpc::ServerContext *, const api::v1::ChatIdRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto LeaveChat(grpc::ServerContext *, const api::v1::ChatIdRequest *, api::v1::Empty *)
            -> grpc::Status override;
        auto GetActiveChats(grpc::ServerContext *, const api::v1::Empty *, api::v1::ActiveChatsResponse *)
            -> grpc::Status override;
        auto SendDhParameters(grpc::ServerContext *, const api::v1::DhPayload *, api::v1::Empty *)
            -> grpc::Status override;
        auto UploadCipherStream(grpc::ServerContext *, grpc::ServerReader<api::v1::CipherFragment> *, api::v1::UploadAck *)
            -> grpc::Status override;
        auto SubscribeEvents(grpc::ServerContext *, const api::v1::Empty *, grpc::ServerWriter<api::v1::ServerEvent> *)
            -> grpc::Status override;

    private:
        std::shared_ptr<services::ChatService> chats_;
        std::shared_ptr<Authorization> authorization_;
    };

    class Server {
    public:
        Server(
            config::NetworkConfig config, std::shared_ptr<AuthEndpoint> auth,
            std::shared_ptr<ContactEndpoint> contacts, std::shared_ptr<ChatEndpoint> chats
        );

        auto Run() -> void;

    private:
        config::NetworkConfig config_;
        std::shared_ptr<AuthEndpoint> auth_;
        std::shared_ptr<ContactEndpoint> contacts_;
        std::shared_ptr<ChatEndpoint> chats_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_RPC_SERVER_H
