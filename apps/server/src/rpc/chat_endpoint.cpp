#include <krypton/rpc/chat_endpoint.h>

#include <krypton/api/chat.h>
#include <krypton/rpc/middlewares.h>
#include <krypton/server/error.h>


namespace krypton::server::rpc {

    namespace {

        using namespace std::chrono_literals;

        // TODO: check
        auto WriteRoom(
            const ChatRoom &room,
            const Session &session,
            api::v1::ChatSessionInfo &response
        ) -> void {
            const auto &peer = room.Other(session.user.id).user;
            response.set_chat_id(room.id);
            response.set_peer_login(peer.login);
            api::WriteCipherSettings(room.cipher, *response.mutable_cipher());
            response.set_is_connected(room.IsConnected(session));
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
        api::v1::ChatSessionInfo *response
    ) -> grpc::Status {
        return RunAuthorized("CreateChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            if (!request->has_cipher()) {
                throw Error(ErrorCode::InvalidArgument, "Cipher settings are required");
            }

            const auto cipher = api::ReadCipherSettings(request->cipher());

            const auto chat = chats_->Create(auth_context.session.user, request->peer_user_id(), cipher);

            WriteRoom(chat, auth_context.session, *response);
        });
    }

    auto ChatEndpoint::CloseChat(
        grpc::ServerContext *context,
        const api::v1::ChatIdRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("CloseChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            chats_->Close(auth_context.session.user, request->chat_id());
        });
    }

    auto ChatEndpoint::JoinChat(
        grpc::ServerContext *context,
        const api::v1::ChatIdRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("JoinChat", *context, *auth_, [&](const AuthContext &auth_context) {
            chats_->SetConnected(auth_context.session, request->chat_id(), PresenceChange::Join);
        });
    }

    auto ChatEndpoint::LeaveChat(
        grpc::ServerContext *context,
        const api::v1::LeaveChatRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("LeaveChat", *context, *auth_, [&] (const AuthContext &auth_context) {
            const auto change = request->both() ? PresenceChange::LeaveBoth : PresenceChange::Leave;

            chats_->SetConnected(auth_context.session, request->chat_id(), change);
        });
    }

    auto ChatEndpoint::GetActiveChats(
        grpc::ServerContext *context,
        const api::v1::Empty *,
        api::v1::ActiveChatsResponse *response
    ) -> grpc::Status {
        return RunAuthorized("GetActiveChats", *context, *auth_, [&] (const AuthContext &auth_context) {
            for (const auto &room : chats_->List(auth_context.session.user)) {
                WriteRoom(room, auth_context.session, *response->add_chats());
            }
        });
    }

    auto ChatEndpoint::SendPublicKey(
        grpc::ServerContext *context,
        const api::v1::DhPublicKey *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("SendPublicKey", *context, *auth_, [&] (const AuthContext &auth_context) {
            chats_->RelayDh(auth_context.session, *request);
        });
    }

    auto ChatEndpoint::UploadCipherStream(
        grpc::ServerContext *context,
        grpc::ServerReader<api::v1::CipherFragment> *reader,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("UploadCipherStream", *context, *auth_, [&] (AuthContext &auth_context) {
            api::v1::CipherFragment fragment;

            if (!reader->Read(&fragment)) {
                auth_context.CheckCancelled();

                throw Error(ErrorCode::InvalidArgument, "Transfer stream is empty");
            }

            const auto chat_id = fragment.chat_id();

            auto upload = chats_->OpenUpload(auth_context.session, fragment);

            do {
                auth_context.Refresh();

                const auto chat = chats_->ConnectedChat(auth_context.session, chat_id);

                upload.Push(chat, fragment);
            } while (reader->Read(&fragment));

            auth_context.Refresh();

            const auto chat = chats_->ConnectedChat(auth_context.session, chat_id);

            upload.Finish(chat);
        });
    }

    auto ChatEndpoint::SubscribeEvents(
        grpc::ServerContext *context,
        const api::v1::Empty *,
        grpc::ServerWriter<api::v1::ServerEvent> *writer
    ) -> grpc::Status {
        return RunAuthorized("SubscribeEvents", *context, *auth_, [&] (AuthContext &auth_context) {
            auto stream = chats_->Subscribe(auth_context.session.user);

            writer->SendInitialMetadata();

            auto next_auth_check = std::chrono::steady_clock::now() + 2s;

            while (!context->IsCancelled()) {
                const auto event = stream.Next(auth_context.session, 200ms);
                const auto now = std::chrono::steady_clock::now();

                if (event || now >= next_auth_check) {
                    auth_context.Refresh();

                    next_auth_check = now + 2s;
                }

                if (event) {
                    if (!writer->Write(*event)) {
                        return;
                    }

                    stream.Ack();
                }
            }
        });
    }

} // namespace krypton::server::rpc
