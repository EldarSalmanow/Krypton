#include <krypton/rpc/chat_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        auto WriteChat(
            const ChatRoom &room,
            const Session &session,
            api::v1::Chat &response
        ) -> void {
            response.set_id(room.id);
            response.set_peer_login(room.Other(session.user.id).user.login);
            *response.mutable_cipher() = room.cipher;
            response.set_connected(room.IsConnected(session.user.id));
        }

    } // namespace

    ChatEndpoint::ChatEndpoint(
        std::shared_ptr<services::ChatService> chats,
        std::shared_ptr<services::AuthService> auth
    ) : chats_(std::move(chats)),
        auth_(std::move(auth)) {}

    auto ChatEndpoint::CreateChat(
        grpc::ServerContext *context,
        const api::v1::CreateChatRequest *request,
        api::v1::Chat *response
    ) -> grpc::Status {
        return RunAuthorized("CreateChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            const auto room = chats_->Create(auth_context.session.user, request->peer_user_id(), request->cipher());

            WriteChat(room, auth_context.session, *response);
        });
    }

    auto ChatEndpoint::DeleteChat(
        grpc::ServerContext *context,
        const api::v1::DeleteChatRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("DeleteChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            chats_->Delete(auth_context.session.user, request->chat_id());
        });
    }

    auto ChatEndpoint::JoinChat(
        grpc::ServerContext *context,
        const api::v1::JoinChatRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("JoinChat", *context, *auth_, [&](const AuthContext &auth_context) {
            chats_->SetConnected(auth_context.session, request->chat_id(), PresenceChange::Join);
        });
    }

    auto ChatEndpoint::LeaveChat(
        grpc::ServerContext *context,
        const api::v1::LeaveChatRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("LeaveChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            const auto change = request->both() ? PresenceChange::LeaveBoth : PresenceChange::Leave;

            chats_->SetConnected(auth_context.session, request->chat_id(), change);
        });
    }

    auto ChatEndpoint::ListChats(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        api::v1::ListChatsResponse *response
    ) -> grpc::Status {
        return RunAuthorized("ListChats", *context, *auth_, [&] (const AuthContext &auth_context) {
            for (const auto &room : chats_->List(auth_context.session.user)) {
                WriteChat(room, auth_context.session, *response->add_chats());
            }
        });
    }

    auto ChatEndpoint::SendPublicKey(
        grpc::ServerContext *context,
        const api::v1::SendPublicKeyRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("SendPublicKey", *context, *auth_, [&] (const AuthContext &auth_context) {
            chats_->SendPublicKey(auth_context.session.user, request->chat_id(), request->public_key());
        });
    }

} // namespace krypton::server::rpc
