#include <krypton/rpc/server.h>
#include <krypton/rpc/cipher_fragment.h>

#include <spdlog/spdlog.h>

#include <iterator>
#include <type_traits>


namespace krypton::server::rpc {
    namespace {
        namespace wire = api::v1;
        using namespace domain;
        using namespace std::chrono_literals;

        auto ToGrpcCode(ErrorCode code) -> grpc::StatusCode {
            switch (code) {
                case ErrorCode::InvalidArgument: return grpc::StatusCode::INVALID_ARGUMENT;
                case ErrorCode::Unauthenticated: return grpc::StatusCode::UNAUTHENTICATED;
                case ErrorCode::NotFound: return grpc::StatusCode::NOT_FOUND;
                case ErrorCode::AlreadyExists: return grpc::StatusCode::ALREADY_EXISTS;
                case ErrorCode::FailedPrecondition: return grpc::StatusCode::FAILED_PRECONDITION;
                case ErrorCode::ResourceExhausted: return grpc::StatusCode::RESOURCE_EXHAUSTED;
                case ErrorCode::Unavailable: return grpc::StatusCode::UNAVAILABLE;
                case ErrorCode::Cancelled: return grpc::StatusCode::CANCELLED;
            }
            return grpc::StatusCode::INTERNAL;
        }

        template<typename Operation>
        auto Handle(const char *name, Operation operation) -> grpc::Status {
            try {
                operation();
                return grpc::Status::OK;
            } catch (const Error &error) {
                return { ToGrpcCode(error.Code()), error.what() };
            } catch (const std::exception &error) {
                spdlog::error("{} failed: {}", name, error.what());
                return { grpc::StatusCode::INTERNAL, "Internal server error" };
            }
        }

        auto WriteAuth(const AuthResult &result, wire::AuthResponse &response) -> void {
            response.set_access_token(result.access_token);
            response.set_user_id(result.user.id);
            response.set_login(result.user.login);
        }

        auto WriteRoom(const ChatRoom &room, const Session &session, wire::ChatSessionInfo &response) -> void {
            const auto &peer = room.Other(session.user.id).user;
            response.set_chat_id(room.id);
            response.set_peer_user_id(peer.id);
            response.set_peer_login(peer.login);
            response.set_algorithm(static_cast<wire::CipherAlgorithm>(room.cipher.algorithm));
            response.set_mode(static_cast<wire::CipherMode>(room.cipher.mode));
            response.set_padding(static_cast<wire::PaddingMode>(room.cipher.padding));
            response.set_is_connected(!room.closed && room.Participant(session.user.id).session_digest == session.token_digest);
        }

        auto WriteControl(const ControlEvent &event, const Session &session, wire::ServerEvent &response) -> void {
            std::visit([&](const auto &data) {
                using Event = std::decay_t<decltype(data)>;
                if constexpr (std::is_same_v<Event, ContactEvent>) {
                    auto *output = response.mutable_contact_event();
                    output->set_type(static_cast<wire::ContactEvent::Type>(data.type));
                    output->set_user_id(data.user.id);
                    output->set_login(data.user.login);
                    output->set_request_id(data.request_id);
                } else if constexpr (std::is_same_v<Event, ChatEvent>) {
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

        auto CheckCancelled(const grpc::ServerContext &context) -> void {
            if (context.IsCancelled()) {
                throw Error(ErrorCode::Cancelled, "RPC was cancelled");
            }
        }
    } // namespace

    Authorization::Authorization(std::shared_ptr<services::AuthService> auth) : auth_(std::move(auth)) {}

    auto Authorization::Require(const grpc::ServerContext &context) const -> Session {
        constexpr std::string_view PREFIX = "Bearer ";
        const auto [first, last] = context.client_metadata().equal_range("authorization");
        if (first == last || std::next(first) != last) {
            throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
        }
        const auto &metadata = first->second;
        const std::string_view value(metadata.data(), metadata.size());
        if (!value.starts_with(PREFIX)) {
            throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
        }
        return auth_->Authenticate(value.substr(PREFIX.size()));
    }

    AuthEndpoint::AuthEndpoint(
        std::shared_ptr<services::AuthService> auth, std::shared_ptr<Authorization> authorization
    ) : auth_(std::move(auth)), authorization_(std::move(authorization)) {}

    auto AuthEndpoint::Register(
        grpc::ServerContext *, const wire::AuthRequest *request, wire::AuthResponse *response
    ) -> grpc::Status {
        return Handle("Register", [&] {
            WriteAuth(auth_->Register(request->login(), request->password()), *response);
        });
    }

    auto AuthEndpoint::Login(
        grpc::ServerContext *, const wire::AuthRequest *request, wire::AuthResponse *response
    ) -> grpc::Status {
        return Handle("Login", [&] {
            WriteAuth(auth_->Login(request->login(), request->password()), *response);
        });
    }

    auto AuthEndpoint::Logout(grpc::ServerContext *context, const wire::Empty *, wire::Empty *) -> grpc::Status {
        return Handle("Logout", [&] {
            auth_->Logout(authorization_->Require(*context));
        });
    }

    ContactEndpoint::ContactEndpoint(
        std::shared_ptr<services::ContactService> contacts, std::shared_ptr<Authorization> authorization
    ) : contacts_(std::move(contacts)), authorization_(std::move(authorization)) {}

    auto ContactEndpoint::SendContactRequest(
        grpc::ServerContext *context, const wire::ContactTargetRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("SendContactRequest", [&] {
            contacts_->Request(authorization_->Require(*context).user, request->target_login_or_id());
        });
    }

    auto ContactEndpoint::RespondContactRequest(
        grpc::ServerContext *context, const wire::RespondRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("RespondContactRequest", [&] {
            contacts_->Respond(authorization_->Require(*context).user, request->request_id(), request->accept());
        });
    }

    auto ContactEndpoint::RemoveContact(
        grpc::ServerContext *context, const wire::ContactTargetRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("RemoveContact", [&] {
            contacts_->Remove(authorization_->Require(*context).user, request->target_login_or_id());
        });
    }

    auto ContactEndpoint::GetContactsSnapshot(
        grpc::ServerContext *context, const wire::Empty *, wire::ContactsSnapshotResponse *response
    ) -> grpc::Status {
        return Handle("GetContactsSnapshot", [&] {
            const auto session = authorization_->Require(*context);
            for (const auto &relation : contacts_->List(session.user)) {
                if (relation.accepted) {
                    const auto &peer = relation.Peer(session.user.id);
                    auto *contact = response->add_contacts();
                    contact->set_user_id(peer.id);
                    contact->set_login(peer.login);
                } else if (relation.recipient.id == session.user.id) {
                    auto *incoming = response->add_incoming_requests();
                    incoming->set_request_id(relation.request_id);
                    incoming->set_from_user_id(relation.requester.id);
                    incoming->set_from_login(relation.requester.login);
                }
            }
        });
    }

    ChatEndpoint::ChatEndpoint(
        std::shared_ptr<services::ChatService> chats, std::shared_ptr<Authorization> authorization
    ) : chats_(std::move(chats)), authorization_(std::move(authorization)) {}

    auto ChatEndpoint::CreateChat(
        grpc::ServerContext *context, const wire::CreateChatRequest *request, wire::ChatSessionInfo *response
    ) -> grpc::Status {
        return Handle("CreateChat", [&] {
            const auto session = authorization_->Require(*context);
            const CipherSettings cipher{
                static_cast<CipherAlgorithm>(request->algorithm()),
                static_cast<CipherMode>(request->mode()),
                static_cast<PaddingMode>(request->padding())
            };
            WriteRoom(chats_->Create(session.user, request->peer_user_id(), cipher), session, *response);
        });
    }

    auto ChatEndpoint::CloseChat(
        grpc::ServerContext *context, const wire::ChatIdRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("CloseChat", [&] {
            chats_->Close(authorization_->Require(*context).user, request->chat_id());
        });
    }

    auto ChatEndpoint::JoinChat(
        grpc::ServerContext *context, const wire::ChatIdRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("JoinChat", [&] {
            chats_->SetConnected(authorization_->Require(*context), request->chat_id(), true);
        });
    }

    auto ChatEndpoint::LeaveChat(
        grpc::ServerContext *context, const wire::ChatIdRequest *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("LeaveChat", [&] {
            chats_->SetConnected(authorization_->Require(*context), request->chat_id(), false);
        });
    }

    auto ChatEndpoint::GetActiveChats(
        grpc::ServerContext *context, const wire::Empty *, wire::ActiveChatsResponse *response
    ) -> grpc::Status {
        return Handle("GetActiveChats", [&] {
            const auto session = authorization_->Require(*context);
            for (const auto &room : chats_->List(session.user)) {
                WriteRoom(room, session, *response->add_chats());
            }
        });
    }

    auto ChatEndpoint::SendDhParameters(
        grpc::ServerContext *context, const wire::DhPayload *request, wire::Empty *
    ) -> grpc::Status {
        return Handle("SendDhParameters", [&] {
            chats_->RelayDh(authorization_->Require(*context), {
                request->chat_id(), request->p(), request->g(), request->public_key()
            });
        });
    }

    auto ChatEndpoint::UploadCipherStream(
        grpc::ServerContext *context, grpc::ServerReader<wire::CipherFragment> *reader, wire::UploadAck *response
    ) -> grpc::Status {
        return Handle("UploadCipherStream", [&] {
            const auto session = authorization_->Require(*context);
            wire::CipherFragment wire_fragment;
            if (!reader->Read(&wire_fragment)) {
                CheckCancelled(*context);
                throw Error(ErrorCode::InvalidArgument, "Transfer stream is empty");
            }
            auto fragment = ReadFragment(wire_fragment);
            const auto chat_id = fragment.chat_id;
            const auto transfer_id = fragment.transfer_id;
            auto upload = chats_->OpenUpload(session, fragment);
            do {
                CheckCancelled(*context);
                const auto current_session = authorization_->Require(*context);
                upload.Push(chats_->ConnectedChat(current_session, chat_id), fragment);
                if (!reader->Read(&wire_fragment)) {
                    break;
                }
                fragment = ReadFragment(wire_fragment);
            } while (true);
            CheckCancelled(*context);
            const auto room = chats_->ConnectedChat(authorization_->Require(*context), chat_id);
            response->set_accepted(upload.Finish(room));
            response->set_transfer_id(transfer_id);
        });
    }

    auto ChatEndpoint::SubscribeEvents(
        grpc::ServerContext *context, const wire::Empty *, grpc::ServerWriter<wire::ServerEvent> *writer
    ) -> grpc::Status {
        return Handle("SubscribeEvents", [&] {
            const auto session = authorization_->Require(*context);
            const auto events = chats_->Subscribe(session.user);
            const auto consumer = chats_->Consume(session.user);
            writer->SendInitialMetadata();
            auto last_authorized = std::chrono::steady_clock::now();
            while (!context->IsCancelled()) {
                const auto control = events->Next();
                if (control) {
                    authorization_->Require(*context);
                    const auto *dh = std::get_if<DhEvent>(&*control);
                    if (!dh || chats_->CanDeliver(session, *dh)) {
                        wire::ServerEvent event;
                        WriteControl(*control, session, event);
                        if (!writer->Write(event)) {
                            return;
                        }
                    }
                }

                const auto delivery = consumer->Next(control ? 0ms : 200ms);
                if (delivery) {
                    CheckCancelled(*context);
                    authorization_->Require(*context);
                    if (chats_->CanDeliver(session, *delivery)) {
                        wire::ServerEvent event;
                        WriteFragment(delivery->fragment, *event.mutable_cipher_fragment());
                        if (!writer->Write(event)) {
                            return;
                        }
                    }
                    consumer->Acknowledge(delivery->tag);
                }
                const auto now = std::chrono::steady_clock::now();
                if (now - last_authorized >= 2s) {
                    authorization_->Require(*context);
                    last_authorized = now;
                }
            }
        });
    }

} // namespace krypton::server::rpc
