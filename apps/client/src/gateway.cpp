#include <krypton/client/gateway.h>

#include <krypton/api/protocol.h>

#include <grpcpp/grpcpp.h>

#include <chrono>
#include <stdexcept>


namespace krypton::client {

    namespace wire = api::v1;

    namespace {

        using google::protobuf::Empty;
        using namespace std::chrono_literals;

        auto Check(const grpc::Status &status) -> void {
            if (!status.ok()) {
                throw std::runtime_error(status.error_message());
            }
        }

    } // namespace

    Gateway::Gateway(const std::string &address) {
        const auto channel = grpc::CreateChannel(address, grpc::InsecureChannelCredentials());

        auth_ = wire::AuthService::NewStub(channel);
        contacts_ = wire::ContactService::NewStub(channel);
        chats_ = wire::ChatService::NewStub(channel);
        notifications_ = wire::NotificationService::NewStub(channel);
        transfers_ = wire::TransferService::NewStub(channel);
    }

    Gateway::~Gateway() {
        StopListening();
    }

    auto Gateway::Authorize(grpc::ClientContext &context) const -> void {
        if (!token_.empty()) {
            context.AddMetadata(std::string(api::AUTH_METADATA_KEY), api::MakeBearerHeader(token_));
        }
    }

    auto Gateway::Prepare(grpc::ClientContext &context) const -> void {
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + 8s);
    }

    auto Gateway::Register(
        const std::string &login,
        const std::string &password
    ) -> wire::AuthResponse {
        grpc::ClientContext context;
        Prepare(context);

        wire::RegisterRequest request;
        request.set_login(login);
        request.set_password(password);
        wire::AuthResponse response;

        Check(auth_->Register(&context, request, &response));
        token_ = response.access_token();
        return response;
    }

    auto Gateway::Login(
        const std::string &login,
        const std::string &password
    ) -> wire::AuthResponse {
        grpc::ClientContext context;
        Prepare(context);

        wire::LoginRequest request;
        request.set_login(login);
        request.set_password(password);
        wire::AuthResponse response;

        Check(auth_->Login(&context, request, &response));
        token_ = response.access_token();
        return response;
    }

    auto Gateway::Logout() -> void {
        grpc::ClientContext context;
        Prepare(context);

        Empty response;

        Check(auth_->Logout(&context, Empty{}, &response));
    }

    auto Gateway::ListContacts() -> wire::ListContactsResponse {
        grpc::ClientContext context;
        Prepare(context);

        wire::ListContactsResponse response;

        Check(contacts_->ListContacts(&context, Empty{}, &response));
        return response;
    }

    auto Gateway::CreateInvite(const std::string &login) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::CreateInviteRequest request;
        request.set_login(login);
        Empty response;

        Check(contacts_->CreateInvite(&context, request, &response));
    }

    auto Gateway::RespondToInvite(const std::string &invite_id, bool accept) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::RespondToInviteRequest request;
        request.set_invite_id(invite_id);
        request.set_accept(accept);
        Empty response;

        Check(contacts_->RespondToInvite(&context, request, &response));
    }

    auto Gateway::DeleteContact(const std::string &user_id) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::DeleteContactRequest request;
        request.set_user_id(user_id);
        Empty response;

        Check(contacts_->DeleteContact(&context, request, &response));
    }

    auto Gateway::ListChats() -> wire::ListChatsResponse {
        grpc::ClientContext context;
        Prepare(context);

        wire::ListChatsResponse response;

        Check(chats_->ListChats(&context, Empty{}, &response));
        return response;
    }

    auto Gateway::CreateChat(
        const std::string &peer_user_id,
        const wire::CipherSettings &cipher
    ) -> wire::Chat {
        grpc::ClientContext context;
        Prepare(context);

        wire::CreateChatRequest request;
        request.set_peer_user_id(peer_user_id);
        *request.mutable_cipher() = cipher;
        wire::Chat response;

        Check(chats_->CreateChat(&context, request, &response));
        return response;
    }

    auto Gateway::JoinChat(const std::string &chat_id) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::JoinChatRequest request;
        request.set_chat_id(chat_id);
        Empty response;

        Check(chats_->JoinChat(&context, request, &response));
    }

    auto Gateway::LeaveChat(const std::string &chat_id, bool both) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::LeaveChatRequest request;
        request.set_chat_id(chat_id);
        request.set_both(both);
        Empty response;

        Check(chats_->LeaveChat(&context, request, &response));
    }

    auto Gateway::DeleteChat(const std::string &chat_id) -> void {
        grpc::ClientContext context;
        Prepare(context);

        wire::DeleteChatRequest request;
        request.set_chat_id(chat_id);
        Empty response;

        Check(chats_->DeleteChat(&context, request, &response));
    }

    auto Gateway::SendPublicKey(
        const std::string &chat_id,
        const std::string &public_key
    ) -> bool {
        grpc::ClientContext context;
        Prepare(context);

        wire::SendPublicKeyRequest request;
        request.set_chat_id(chat_id);
        request.set_public_key(public_key);
        Empty response;

        const auto status = chats_->SendPublicKey(&context, request, &response);
        if (status.error_code() == grpc::StatusCode::FAILED_PRECONDITION ||
            status.error_code() == grpc::StatusCode::NOT_FOUND) {
            return false;
        }

        Check(status);
        return true;
    }

    auto Gateway::Upload(
        const std::string &chat,
        const std::string &id,
        const api::EncryptedData &data,
        const std::function<void(double)> &progress,
        std::stop_token stop
    ) -> void {
        api::TransferWriter writer(chat, id, data);
        grpc::ClientContext context;
        Authorize(context);
        context.set_deadline(std::chrono::system_clock::now() + 5min);
        std::stop_callback cancel(stop, [&context] { context.TryCancel(); });

        Empty response;
        auto stream = transfers_->Upload(&context, &response);
        wire::Fragment fragment;
        bool sent = true;

        while (writer.Next(fragment)) {
            if (stop.stop_requested() || !stream->Write(fragment)) {
                sent = false;
                break;
            }
            progress(writer.Progress());
        }

        const bool closed = stream->WritesDone();
        Check(stream->Finish());
        if (!sent || !closed) {
            throw std::runtime_error("Передача прервана");
        }
    }

    // Ограничиваем число фрагментов в очереди событий рабочего потока.
    auto Gateway::Post(std::stop_token stop, std::function<void()> event) -> void {
        while (!stop.stop_requested()) {
            if (pending_.tryAcquire(1, 50)) {
                QMetaObject::invokeMethod(this, [this, stop, event = std::move(event)] {
                    pending_.release();
                    if (!stop.stop_requested()) {
                        event();
                    }
                }, Qt::QueuedConnection);
                return;
            }
        }
    }

    auto Gateway::StreamReady(grpc::ClientContext &context, std::stop_token stop) -> void {
        if (!context.GetServerInitialMetadata().contains(api::STREAM_READY_METADATA_KEY)) {
            context.TryCancel();
            return;
        }

        Post(stop, [this] {
            if (++ready_ == 2) {
                Q_EMIT Ready();
            }
        });
    }

    auto Gateway::StreamClosed(const grpc::Status &status, std::stop_token stop) -> void {
        const auto reason = status.ok() ? QStringLiteral("Соединение закрыто")
                                        : QString::fromStdString(status.error_message());
        Post(stop, [this, reason] { Q_EMIT Disconnected(reason); });
    }

    auto Gateway::StartListening() -> void {
        StopListening();
        ready_ = 0;

        notification_stream_ = std::jthread([this] (std::stop_token stop) {
            grpc::ClientContext context;
            Authorize(context);
            std::stop_callback cancel(stop, [&context] { context.TryCancel(); });

            auto stream = notifications_->Subscribe(&context, Empty{});
            stream->WaitForInitialMetadata();
            StreamReady(context, stop);

            wire::Notification notification;
            while (!stop.stop_requested() && stream->Read(&notification)) {
                Post(stop, [this, event = std::move(notification)] { Q_EMIT NotificationReceived(event); });
            }
            StreamClosed(stream->Finish(), stop);
        });

        transfer_stream_ = std::jthread([this] (std::stop_token stop) {
            grpc::ClientContext context;
            Authorize(context);
            std::stop_callback cancel(stop, [&context] { context.TryCancel(); });

            auto stream = transfers_->Receive(&context, Empty{});
            stream->WaitForInitialMetadata();
            StreamReady(context, stop);

            wire::Fragment fragment;
            while (!stop.stop_requested() && stream->Read(&fragment)) {
                Post(stop, [this, data = std::move(fragment)] { Q_EMIT FragmentReceived(data); });
            }
            StreamClosed(stream->Finish(), stop);
        });
    }

    auto Gateway::StopListening() -> void {
        notification_stream_.request_stop();
        transfer_stream_.request_stop();

        if (notification_stream_.joinable()) {
            notification_stream_.join();
        }
        if (transfer_stream_.joinable()) {
            transfer_stream_.join();
        }
    }

} // namespace krypton::client
