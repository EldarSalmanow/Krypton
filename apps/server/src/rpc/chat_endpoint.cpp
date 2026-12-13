#include <krypton/rpc/chat_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        using namespace std::chrono_literals;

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
            const auto chat = chats_->Create(auth_context.session.user, request->peer_user_id(), request->cipher());

            WriteChat(chat, auth_context.session, *response);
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
            chats_->SendPublicKey(auth_context.session, request->chat_id(), request->public_key());
        });
    }

    auto ChatEndpoint::UploadCipherStream(
        grpc::ServerContext *context,
        grpc::ServerReader<api::v1::CipherFragment> *reader,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("UploadCipherStream", *context, *auth_, [&] (AuthContext &auth_context) {
            auto read_fragment = [&] (api::v1::CipherFragment &fragment) {
                if (!reader->Read(&fragment)) {
                    auth_context.CheckCancelled();

                    return false;
                }

                auth_context.RefreshIfDue(2s);

                return true;
            };

            chats_->OpenUpload(auth_context.session, read_fragment);
        });
    }

    auto ChatEndpoint::ReceiveCipherStream(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        grpc::ServerWriter<api::v1::CipherFragment> *writer
    ) -> grpc::Status {
        return RunAuthorized("ReceiveCipherStream", *context, *auth_, [&] (AuthContext &auth_context) {
            writer->SendInitialMetadata();

            chats_->OpenDownload(
                auth_context.session,
                [context] {
                    return context->IsCancelled();
                },
                [&] (const bool has_data) {
                    auth_context.RefreshIf(has_data, 2s);
                },
                [writer] (const api::v1::CipherFragment &fragment) {
                    return writer->Write(fragment);
                }
            );
        });
    }

} // namespace krypton::server::rpc
