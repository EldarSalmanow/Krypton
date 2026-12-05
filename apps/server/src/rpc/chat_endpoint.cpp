#include <krypton/rpc/chat_endpoint.h>
#include <krypton/server/error.h>
#include <krypton/wire/cipher_fragment.h>

#include "request.h"

#include <type_traits>


namespace krypton::server::rpc {
    namespace {
        namespace wire = api::v1;
        using namespace std::chrono_literals;

        auto WriteRoom(
            const ChatRoom &room,
            const Session &session,
            wire::ChatSessionInfo &response
        ) -> void {
            const auto &peer = room.Other(session.user.id).user;
            response.set_chat_id(room.id);
            response.set_peer_user_id(peer.id);
            response.set_peer_login(peer.login);
            response.set_algorithm(static_cast<wire::CipherAlgorithm>(room.cipher.algorithm));
            response.set_mode(static_cast<wire::CipherMode>(room.cipher.mode));
            response.set_padding(static_cast<wire::PaddingMode>(room.cipher.padding));
            response.set_is_connected(!room.closed && room.Participant(session.user.id).session_digest == session.token_digest);
        }

        auto WriteControl(
            const events::ControlEvent &event,
            const Session &session,
            wire::ServerEvent &response
        ) -> void {
            std::visit([&](const auto &data) {
                using Event = std::decay_t<decltype(data)>;
                if constexpr (std::is_same_v<Event, events::ContactEvent>) {
                    auto *output = response.mutable_contact_event();
                    output->set_type(static_cast<wire::ContactEvent::Type>(data.type));
                    output->set_user_id(data.user.id);
                    output->set_login(data.user.login);
                    output->set_request_id(data.request_id);
                } else if constexpr (std::is_same_v<Event, events::ChatEvent>) {
                    auto *output = response.mutable_chat_event();
                    output->set_type(static_cast<wire::ChatLifecycleEvent::Type>(data.type));
                    WriteRoom(data.room, session, *output->mutable_chat());
                } else {
                    auto *output = response.mutable_dh_payload();
                    output->set_chat_id(data.packet.chat_id);
                    output->set_p(data.packet.p);
                    output->set_g(data.packet.g);
                    output->set_public_key(data.packet.public_key);
                }
            }, event);
        }

        auto CheckCancelled(
            const grpc::ServerContext &context
        ) -> void {
            if (context.IsCancelled()) {
                throw Error(ErrorCode::Cancelled, "RPC was cancelled");
            }
        }
    } // namespace

    ChatEndpoint::ChatEndpoint(
        std::shared_ptr<services::ChatService> chats,
        std::shared_ptr<services::AuthService> auth
    ) : chats_(std::move(chats)), auth_(std::move(auth)) {}

    auto ChatEndpoint::CreateChat(
        grpc::ServerContext *context,
        const wire::CreateChatRequest *request,
        wire::ChatSessionInfo *response
    ) -> grpc::Status try {
        const auto session = RequireSession(*context, *auth_);
        const CipherSettings cipher{
            static_cast<CipherAlgorithm>(request->algorithm()),
            static_cast<CipherMode>(request->mode()),
            static_cast<PaddingMode>(request->padding())
        };
        WriteRoom(chats_->Create(session.user, request->peer_user_id(), cipher), session, *response);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("CreateChat", error);
    }

    auto ChatEndpoint::CloseChat(
        grpc::ServerContext *context,
        const wire::ChatIdRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        chats_->Close(RequireSession(*context, *auth_).user, request->chat_id());
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("CloseChat", error);
    }

    auto ChatEndpoint::JoinChat(
        grpc::ServerContext *context,
        const wire::ChatIdRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        chats_->SetConnected(RequireSession(*context, *auth_), request->chat_id(), true);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("JoinChat", error);
    }

    auto ChatEndpoint::LeaveChat(
        grpc::ServerContext *context,
        const wire::ChatIdRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        chats_->SetConnected(RequireSession(*context, *auth_), request->chat_id(), false);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("LeaveChat", error);
    }

    auto ChatEndpoint::GetActiveChats(
        grpc::ServerContext *context,
        const wire::Empty *,
        wire::ActiveChatsResponse *response
    ) -> grpc::Status try {
        const auto session = RequireSession(*context, *auth_);
        for (const auto &room : chats_->List(session.user)) {
            WriteRoom(room, session, *response->add_chats());
        }
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("GetActiveChats", error);
    }

    auto ChatEndpoint::SendDhParameters(
        grpc::ServerContext *context,
        const wire::DhPayload *request,
        wire::Empty *
    ) -> grpc::Status try {
        chats_->RelayDh(RequireSession(*context, *auth_), {
            request->chat_id(), request->p(), request->g(), request->public_key()
        });
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("SendDhParameters", error);
    }

    auto ChatEndpoint::UploadCipherStream(
        grpc::ServerContext *context,
        grpc::ServerReader<wire::CipherFragment> *reader,
        wire::UploadAck *response
    ) -> grpc::Status try {
        const auto session = RequireSession(*context, *auth_);
        wire::CipherFragment wire_fragment;
        if (!reader->Read(&wire_fragment)) {
            CheckCancelled(*context);
            throw Error(ErrorCode::InvalidArgument, "Transfer stream is empty");
        }
        const auto chat_id = wire_fragment.chat_id();
        const auto transfer_id = wire_fragment.transfer_id();
        auto fragment = ReadFragment(wire_fragment);
        auto upload = chats_->OpenUpload(session, fragment);
        for (;;) {
            CheckCancelled(*context);
            const auto current_session = RequireSession(*context, *auth_);
            upload.Push(chats_->ConnectedChat(current_session, chat_id), fragment);
            if (!reader->Read(&wire_fragment)) {
                break;
            }
            fragment = ReadFragment(wire_fragment);
        }
        CheckCancelled(*context);
        const auto room = chats_->ConnectedChat(RequireSession(*context, *auth_), chat_id);
        response->set_accepted(upload.Finish(room));
        response->set_transfer_id(transfer_id);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("UploadCipherStream", error);
    }

    auto ChatEndpoint::SubscribeEvents(
        grpc::ServerContext *context,
        const wire::Empty *,
        grpc::ServerWriter<wire::ServerEvent> *writer
    ) -> grpc::Status try {
        const auto session = RequireSession(*context, *auth_);
        const auto [subscription, consumer] = chats_->Subscribe(session.user);
        writer->SendInitialMetadata();
        auto next_auth_check = std::chrono::steady_clock::now() + 2s;
        while (!context->IsCancelled()) {
            const auto control = subscription->Next();
            const auto delivery = consumer->Next(control ? 0ms : 200ms);
            const auto now = std::chrono::steady_clock::now();
            if (control || delivery || now >= next_auth_check) {
                CheckCancelled(*context);
                RequireSession(*context, *auth_);
                next_auth_check = now + 2s;
            }

            if (control) {
                const auto *dh = std::get_if<events::DhEvent>(&*control);
                if (!dh || chats_->CanDeliver(session, *dh)) {
                    wire::ServerEvent event;
                    WriteControl(*control, session, event);
                    if (!writer->Write(event)) {
                        return grpc::Status::OK;
                    }
                }
            }

            if (delivery) {
                if (chats_->CanDeliver(session, *delivery)) {
                    wire::ServerEvent event;
                    WriteFragment(delivery->fragment, *event.mutable_cipher_fragment());
                    if (!writer->Write(event)) {
                        return grpc::Status::OK;
                    }
                }
                consumer->Acknowledge(delivery->tag);
            }
        }
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("SubscribeEvents", error);
    }

} // namespace krypton::server::rpc
