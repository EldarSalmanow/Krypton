#include <krypton/client/gateway.h>

#include <krypton/api/protocol.h>

#include <auth.grpc.pb.h>
#include <chat.grpc.pb.h>
#include <contacts.grpc.pb.h>
#include <grpcpp/grpcpp.h>

#include <chrono>
#include <stdexcept>
#include <thread>

namespace krypton::client {

    namespace {
        using google::protobuf::Empty;
        using namespace std::chrono_literals;

        auto Check(const grpc::Status &status) -> void {
            if (!status.ok()) {
                throw std::runtime_error(status.error_message());
            }
        }
    }

    struct Gateway::Connection {
        std::unique_ptr<wire::AuthService::Stub> auth;
        std::unique_ptr<wire::ContactService::Stub> contacts;
        std::unique_ptr<wire::ChatService::Stub> chats;
        std::string token;
        std::jthread stream;
    };

    Gateway::Gateway(const std::string &address) : connection_(std::make_unique<Connection>()) {
        const auto channel = grpc::CreateChannel(address, grpc::InsecureChannelCredentials());
        connection_->auth = wire::AuthService::NewStub(channel);
        connection_->contacts = wire::ContactService::NewStub(channel);
        connection_->chats = wire::ChatService::NewStub(channel);
    }

    Gateway::~Gateway() {
        Stop();
    }

    auto Gateway::Authorize(grpc::ClientContext &context) const -> void {
        if (!connection_->token.empty()) {
            context.AddMetadata(std::string(api::AUTH_METADATA_KEY), api::MakeBearerHeader(connection_->token));
        }
    }

    auto Gateway::Prepare(grpc::ClientContext &context) const -> void {
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + 8s);
    }

    template<typename Stub, typename Request, typename Response>
    auto Gateway::Call(Stub &stub, grpc::Status (Stub::*method)(grpc::ClientContext *, const Request &, Response *),
                       const Request &request) -> Response {
        grpc::ClientContext context;
        Prepare(context);
        Response response;
        Check((stub.*method)(&context, request, &response));
        return response;
    }

    auto Gateway::Login(const std::string &login, const std::string &password, bool registration) -> wire::AuthResponse {
        const auto request = [&]<typename Request>() {
            Request data;
            data.set_login(login);
            data.set_password(password);
            return data;
        };
        auto response = registration
            ? Call(*connection_->auth, &wire::AuthService::Stub::Register, request.operator()<wire::RegisterRequest>())
            : Call(*connection_->auth, &wire::AuthService::Stub::Login, request.operator()<wire::LoginRequest>());
        connection_->token = response.access_token();
        return response;
    }

    auto Gateway::Logout() -> void {
        Call(*connection_->auth, &wire::AuthService::Stub::Logout, Empty{});
    }

    auto Gateway::Contacts() -> wire::ListContactsResponse {
        return Call(*connection_->contacts, &wire::ContactService::Stub::ListContacts, Empty{});
    }

    auto Gateway::Invite(const std::string &login) -> void {
        wire::CreateInviteRequest request;
        request.set_login(login);
        Call(*connection_->contacts, &wire::ContactService::Stub::CreateInvite, request);
    }

    auto Gateway::Respond(const std::string &id, bool accept) -> void {
        wire::RespondToInviteRequest request;
        request.set_invite_id(id);
        request.set_accept(accept);
        Call(*connection_->contacts, &wire::ContactService::Stub::RespondToInvite, request);
    }

    auto Gateway::DeleteContact(const std::string &user) -> void {
        wire::DeleteContactRequest request;
        request.set_user_id(user);
        Call(*connection_->contacts, &wire::ContactService::Stub::DeleteContact, request);
    }

    auto Gateway::Chats() -> wire::ListChatsResponse {
        return Call(*connection_->chats, &wire::ChatService::Stub::ListChats, Empty{});
    }

    auto Gateway::Create(const std::string &user, const wire::CipherSettings &cipher) -> wire::Chat {
        wire::CreateChatRequest request;
        request.set_peer_user_id(user);
        *request.mutable_cipher() = cipher;
        return Call(*connection_->chats, &wire::ChatService::Stub::CreateChat, request);
    }

    auto Gateway::Join(const std::string &chat) -> void {
        wire::JoinChatRequest request;
        request.set_chat_id(chat);
        Call(*connection_->chats, &wire::ChatService::Stub::JoinChat, request);
    }

    auto Gateway::Leave(const std::string &chat, bool both) -> void {
        wire::LeaveChatRequest request;
        request.set_chat_id(chat);
        request.set_both(both);
        Call(*connection_->chats, &wire::ChatService::Stub::LeaveChat, request);
    }

    auto Gateway::DeleteChat(const std::string &chat) -> void {
        wire::DeleteChatRequest request;
        request.set_chat_id(chat);
        Call(*connection_->chats, &wire::ChatService::Stub::DeleteChat, request);
    }

    auto Gateway::SendKey(const std::string &chat, const std::string &key) -> bool {
        wire::SendPublicKeyRequest request;
        request.set_chat_id(chat);
        request.set_public_key(key);
        grpc::ClientContext context;
        Prepare(context);
        Empty reply;
        const auto status = connection_->chats->SendPublicKey(&context, request, &reply);
        if (status.error_code() == grpc::StatusCode::FAILED_PRECONDITION ||
            status.error_code() == grpc::StatusCode::NOT_FOUND) {
            return false;
        }
        Check(status);
        return true;
    }

    auto Gateway::Upload(const std::string &chat, const std::string &id, const api::CipherPacket &packet,
                         const std::function<void(double)> &progress, std::stop_token stop) -> void {
        grpc::ClientContext context;
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + 5min);
        std::stop_callback cancel(stop, [&context] { context.TryCancel(); });
        Empty reply;
        auto stream = connection_->chats->UploadCipherStream(&context, &reply);
        const auto sent = api::WriteCipherFragments(chat, id, packet, [&](const auto &chunk, double value) {
            if (stop.stop_requested() || !stream->Write(chunk)) {
                return false;
            }
            progress(value);
            return true;
        });
        stream->WritesDone();
        Check(stream->Finish());
        if (!sent) {
            throw std::runtime_error("Передача прервана");
        }
    }

    auto Gateway::Listen(Listener listener) -> void {
        Stop();
        connection_->stream = std::jthread([this, listener = std::move(listener)](std::stop_token stop) {
            grpc::ClientContext context;
            Authorize(context);
            std::stop_callback cancel(stop, [&context] { context.TryCancel(); });
            auto stream = connection_->chats->SubscribeEvents(&context, Empty{});
            stream->WaitForInitialMetadata();
            if (!stop.stop_requested()) {
                listener(stop, std::monostate{});
            }
            wire::ServerEvent event;
            while (stream->Read(&event)) {
                listener(stop, std::move(event));
            }
            const auto status = stream->Finish();
            if (!stop.stop_requested()) {
                listener(stop, status.ok() ? std::string("Поток событий закрыт") : status.error_message());
            }
        });
    }

    auto Gateway::Stop() -> void {
        if (connection_->stream.joinable()) {
            connection_->stream.request_stop();
            connection_->stream.join();
        }
    }

}
