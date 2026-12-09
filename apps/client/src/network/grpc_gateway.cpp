#include <krypton/client/network/grpc_gateway.h>
#include "auth.grpc.pb.h"
#include "chat.grpc.pb.h"
#include "contacts.grpc.pb.h"

#include <thread>

#include <grpcpp/grpcpp.h>

#include <chrono>
#include <stdexcept>


namespace krypton::client {
    namespace {
        auto Check(const grpc::Status &status) -> void {
            if (!status.ok()) {
                throw std::runtime_error(status.error_message());
            }
        }

    } // namespace

    struct GrpcGateway::State {
        std::unique_ptr<wire::AuthService::Stub> auth;
        std::unique_ptr<wire::ContactService::Stub> contacts;
        std::unique_ptr<wire::ChatService::Stub> chats;
        std::string token;
        std::jthread stream;
    };

    GrpcGateway::GrpcGateway(
        const std::string &address
    ) : state_(std::make_unique<State>()) {
        auto channel = grpc::CreateChannel(address, grpc::InsecureChannelCredentials());
        state_->auth = wire::AuthService::NewStub(channel);
        state_->contacts = wire::ContactService::NewStub(channel);
        state_->chats = wire::ChatService::NewStub(channel);
    }

    GrpcGateway::~GrpcGateway() { StopStream(); }

    auto GrpcGateway::Authorize(grpc::ClientContext &context) const -> void {
        if (!state_->token.empty()) {
            context.AddMetadata("authorization", "Bearer " + state_->token);
        }
    }

    auto GrpcGateway::Deadline(grpc::ClientContext &context) const -> void {
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + std::chrono::seconds(8));
    }

    template<typename Response, typename Stub, typename Request>
    auto GrpcGateway::Call(Stub &stub, grpc::Status (Stub::*method)(grpc::ClientContext *, const Request &, Response *),
                           const Request &request) const -> Response {
        grpc::ClientContext context;
        Deadline(context);
        Response response;
        Check((stub.*method)(&context, request, &response));
        return response;
    }

    auto GrpcGateway::Authenticate(
        const std::string &login,
        const std::string &password,
        bool registration
    ) -> wire::AuthResponse {
        wire::AuthRequest request;
        request.set_login(login);
        request.set_password(password);
        const auto method = registration ? &wire::AuthService::Stub::Register : &wire::AuthService::Stub::Login;
        auto response = Call(*state_->auth, method, request);
        state_->token = response.access_token();
        return response;
    }

    auto GrpcGateway::Logout() -> void {
        Call(*state_->auth, &wire::AuthService::Stub::Logout, wire::Empty{});
    }

    auto GrpcGateway::Contacts() -> wire::ContactsSnapshotResponse {
        return Call(*state_->contacts, &wire::ContactService::Stub::GetContactsSnapshot, wire::Empty{});
    }

    auto GrpcGateway::RequestContact(const std::string &login) -> void {
        wire::ContactLoginRequest request;
        request.set_login(login);
        Call(*state_->contacts, &wire::ContactService::Stub::SendContactRequest, request);
    }

    auto GrpcGateway::Respond(const std::string &id, bool accept) -> void {
        wire::RespondRequest request;
        request.set_request_id(id);
        request.set_accept(accept);
        Call(*state_->contacts, &wire::ContactService::Stub::RespondContactRequest, request);
    }

    auto GrpcGateway::RemoveContact(const std::string &id) -> void {
        wire::ContactIdRequest request;
        request.set_user_id(id);
        Call(*state_->contacts, &wire::ContactService::Stub::RemoveContact, request);
    }

    auto GrpcGateway::Chats() -> wire::ActiveChatsResponse {
        return Call(*state_->chats, &wire::ChatService::Stub::GetActiveChats, wire::Empty{});
    }

    auto GrpcGateway::CreateChat(const wire::CreateChatRequest &request) -> wire::ChatSessionInfo {
        return Call(*state_->chats, &wire::ChatService::Stub::CreateChat, request);
    }

    auto GrpcGateway::JoinChat(const std::string &id) -> void {
        wire::ChatIdRequest request;
        request.set_chat_id(id);
        Call(*state_->chats, &wire::ChatService::Stub::JoinChat, request);
    }

    auto GrpcGateway::LeaveChat(const std::string &id, bool both) -> void {
        wire::LeaveChatRequest request;
        request.set_chat_id(id);
        request.set_both(both);
        Call(*state_->chats, &wire::ChatService::Stub::LeaveChat, request);
    }

    auto GrpcGateway::CloseChat(const std::string &id) -> void {
        wire::ChatIdRequest request;
        request.set_chat_id(id);
        Call(*state_->chats, &wire::ChatService::Stub::CloseChat, request);
    }

    auto GrpcGateway::SendPublicKey(const std::string &id, const std::string &public_key) -> bool {
        grpc::ClientContext context;
        Deadline(context);
        wire::DhPublicKey request;
        request.set_chat_id(id);
        request.set_public_key(public_key);
        wire::Empty response;
        const auto status = state_->chats->SendPublicKey(&context, request, &response);
        if (status.error_code() == grpc::StatusCode::FAILED_PRECONDITION) {
            return false;
        }
        Check(status);
        return true;
    }

    auto GrpcGateway::StartStream(std::function<void(std::stop_token, StreamEvent)> receive) -> void {
        StopStream();
        state_->stream = std::jthread([this, receive = std::move(receive)](std::stop_token stop) {
            try {
                grpc::ClientContext context;
                std::stop_callback cancel(stop, [&] { context.TryCancel(); });
                Authorize(context);
                auto reader = state_->chats->SubscribeEvents(&context, wire::Empty{});
                reader->WaitForInitialMetadata();
                receive(stop, std::monostate{});
                wire::ServerEvent event;
                while (reader->Read(&event)) {
                    receive(stop, std::move(event));
                }
                Check(reader->Finish());
                receive(stop, std::string("Поток событий закрыт"));
            } catch (const std::exception &error) {
                receive(stop, std::string(error.what()));
            }
        });
    }

    auto GrpcGateway::StopStream() -> void {
        if (state_->stream.joinable()) {
            state_->stream.request_stop();
            state_->stream.join();
        }
    }

    auto GrpcGateway::Upload(
        std::stop_token stop,
        const std::string &chat_id,
        const std::string &transfer_id,
        const api::CipherPacket &packet,
        const std::function<void(double)> &progress
    ) -> bool {
        grpc::ClientContext context;
        std::stop_callback cancel(stop, [&] { context.TryCancel(); });
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + std::chrono::minutes(5));
        wire::Empty response;
        auto writer = state_->chats->UploadCipherStream(&context, &response);
        const auto complete = api::WriteCipherFragments(chat_id, transfer_id, packet,
            [&](const wire::CipherFragment &fragment, double value) {
                if (stop.stop_requested() || !writer->Write(fragment)) {
                    return false;
                }
                progress(value);
                return true;
            });
        writer->WritesDone();
        Check(writer->Finish());
        return complete;
    }
} // namespace krypton::client
