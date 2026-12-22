#include <krypton/client/network/grpc_client.h>

#include <krypton/api/protocol.h>

#include <auth.grpc.pb.h>
#include <chat.grpc.pb.h>
#include <contact.grpc.pb.h>
#include <notification.grpc.pb.h>
#include <transfer.grpc.pb.h>

#include <grpcpp/grpcpp.h>
#include <QSemaphore>
#include <spdlog/spdlog.h>

#include <chrono>
#include <optional>
#include <thread>


namespace krypton::client::network {

    namespace {

        auto ToError(
            const grpc::Status &status
        ) -> Error {
            struct Entry {
                grpc::StatusCode grpc;
                ErrorCode code;
                const char *message;
            };

            static constexpr Entry kErrors[] = {
                {grpc::StatusCode::INVALID_ARGUMENT,    ErrorCode::InvalidArgument, "Некорректные параметры запроса"},
                {grpc::StatusCode::NOT_FOUND,           ErrorCode::NotFound,        "Запись не найдена"},
                {grpc::StatusCode::ALREADY_EXISTS,      ErrorCode::AlreadyExists,   "Запись уже существует"},
                {grpc::StatusCode::FAILED_PRECONDITION, ErrorCode::NotReady,        "Операция пока недоступна"},
                {grpc::StatusCode::UNAUTHENTICATED,     ErrorCode::Unauthorized,    "Проверьте данные для входа"},
                {grpc::StatusCode::DEADLINE_EXCEEDED,   ErrorCode::Unavailable,     "Сервер не ответил вовремя"},
                {grpc::StatusCode::UNAVAILABLE,         ErrorCode::Unavailable,     "Сервер недоступен"},
                {grpc::StatusCode::CANCELLED,           ErrorCode::Cancelled,       "Запрос отменён"},
            };

            spdlog::debug("RPC failed ({}): {}", static_cast<int>(status.error_code()), status.error_message());

            for (const auto &entry : kErrors) {
                if (status.error_code() == entry.grpc) {
                    return {.code = entry.code, .message = entry.message};
                }
            }

            return {.code = ErrorCode::Internal, .message = "Ошибка запроса к серверу"};
        }

    } // namespace

    class GrpcClient::Impl {
    public:
        Impl(
            GrpcClient &owner,
            const std::string &address,
            NetworkConfig config
        ) : owner_(owner), config_(std::move(config)) {
            const auto channel = grpc::CreateChannel(address, grpc::InsecureChannelCredentials());

            auth_ = api::v1::AuthService::NewStub(channel);
            contacts_ = api::v1::ContactService::NewStub(channel);
            chats_ = api::v1::ChatService::NewStub(channel);
            notifications_ = api::v1::NotificationService::NewStub(channel);
            transfers_ = api::v1::TransferService::NewStub(channel);
        }

        auto Authenticate(
            Result<api::v1::AuthResponse> response
        ) -> Result<api::v1::Contact>;

        template<
            typename Stub,
            typename Request,
            typename Response
        >
        auto Call(
            Stub &stub,
            grpc::Status (Stub::*method) (
                grpc::ClientContext *,
                const Request &,
                Response *
            ),
            const Request &request
        ) const;

        template<
            typename Message,
            typename Open,
            typename Signal
        >
        auto Listen(
            Open open,
            Signal signal
        ) -> std::jthread;

        auto PrepareContext(
            grpc::ClientContext &context,
            std::optional<std::chrono::seconds> timeout = std::nullopt
        ) const -> void;

        auto Dispatch(
            std::stop_token stop,
            std::function<void()> event
        ) -> void;

        GrpcClient &owner_;
        std::unique_ptr<api::v1::AuthService::Stub> auth_;
        std::unique_ptr<api::v1::ContactService::Stub> contacts_;
        std::unique_ptr<api::v1::ChatService::Stub> chats_;
        std::unique_ptr<api::v1::NotificationService::Stub> notifications_;
        std::unique_ptr<api::v1::TransferService::Stub> transfers_;
        NetworkConfig config_;
        std::string token_;

        std::jthread notification_stream_;
        std::jthread transfer_stream_;
        QSemaphore pending_{16};
        std::uint32_t ready_streams_ = 0;
    };

    template<
        typename Stub,
        typename Request,
        typename Response
    >
    auto GrpcClient::Impl::Call(
        Stub &stub,
        grpc::Status (Stub::*method) (
            grpc::ClientContext *,
            const Request &,
            Response *
        ),
        const Request &request
    ) const {
        using Value = std::conditional_t<
            std::is_same_v<Response, google::protobuf::Empty>, void, Response
        >;

        grpc::ClientContext context;

        PrepareContext(context, config_.request_timeout);

        Response response;

        if (const auto status = (stub.*method)(&context, request, &response); !status.ok()) {
            return Result<Value>(tl::make_unexpected(ToError(status)));
        }

        if constexpr (std::is_void_v<Value>) {
            return Result<>{};
        } else {
            return Result<Value>(std::move(response));
        }
    }

    template<
        typename Message,
        typename Open,
        typename Signal
    >
    auto GrpcClient::Impl::Listen(
        Open open,
        Signal signal
    ) -> std::jthread {
        return std::jthread([this, open, signal] (std::stop_token stop) {
            grpc::ClientContext context;
            PrepareContext(context);

            std::stop_callback cancel(stop, [&context] {
                context.TryCancel();
            });

            auto stream = open(&context);
            stream->WaitForInitialMetadata();

            if (!context.GetServerInitialMetadata().contains(api::STREAM_READY_METADATA_KEY)) {
                context.TryCancel();
            } else {
                Dispatch(stop, [this] {
                    if (++ready_streams_ == 2) {
                        Q_EMIT owner_.StreamsReady();
                    }
                });

                Message message;
                while (!stop.stop_requested() && stream->Read(&message)) {
                    Dispatch(stop, [this, signal, data = std::move(message)] {
                        (owner_.*signal)(data);
                    });
                }
            }

            const auto status = stream->Finish();
            const auto reason = status.ok() ? "Соединение закрыто" : ToError(status).message;

            Dispatch(stop, [this, reason] {
                Q_EMIT owner_.Disconnected(reason);
            });
        });
    }

    auto GrpcClient::Impl::Authenticate(
        Result<api::v1::AuthResponse> response
    ) -> Result<api::v1::Contact> {
        return response.map([this] (const api::v1::AuthResponse &auth) {
            token_ = auth.access_token();

            api::v1::Contact account;
            account.set_user_id(auth.user_id());
            account.set_login(auth.login());

            return account;
        });
    }

    GrpcClient::GrpcClient(
        const std::string &address,
        NetworkConfig config
    ) : impl_(std::make_unique<Impl>(*this, address, std::move(config))) {}

    GrpcClient::~GrpcClient() {
        StopListening();
    }

    auto GrpcClient::Register(
        const std::string &login,
        const std::string &password
    ) -> Result<api::v1::Contact> {
        api::v1::RegisterRequest request;
        request.set_login(login);
        request.set_password(password);

        return impl_->Authenticate(impl_->Call(*impl_->auth_, &api::v1::AuthService::Stub::Register, request));
    }

    auto GrpcClient::Login(
        const std::string &login,
        const std::string &password
    ) -> Result<api::v1::Contact> {
        api::v1::LoginRequest request;
        request.set_login(login);
        request.set_password(password);

        return impl_->Authenticate(impl_->Call(*impl_->auth_, &api::v1::AuthService::Stub::Login, request));
    }

    auto GrpcClient::Logout() -> Result<> {
        return impl_->Call(*impl_->auth_, &api::v1::AuthService::Stub::Logout, google::protobuf::Empty{});
    }

    auto GrpcClient::ListContacts() -> Result<ContactList> {
        return impl_->Call(*impl_->contacts_, &api::v1::ContactService::Stub::ListContacts, google::protobuf::Empty{})
            .map([] (const api::v1::ListContactsResponse &response) {
                return ContactList{
                    {response.contacts().begin(), response.contacts().end()},
                    {response.invites().begin(), response.invites().end()}
                };
            });
    }

    auto GrpcClient::DeleteContact(
        const std::string &user_id
    ) -> Result<> {
        api::v1::DeleteContactRequest request;
        request.set_user_id(user_id);

        return impl_->Call(*impl_->contacts_, &api::v1::ContactService::Stub::DeleteContact, request);
    }

    auto GrpcClient::CreateInvite(
        const std::string &login
    ) -> Result<> {
        api::v1::CreateInviteRequest request;
        request.set_login(login);

        return impl_->Call(*impl_->contacts_, &api::v1::ContactService::Stub::CreateInvite, request);
    }

    auto GrpcClient::RespondToInvite(
        const std::string &invite_id,
        bool accept
    ) -> Result<> {
        api::v1::RespondToInviteRequest request;
        request.set_invite_id(invite_id);
        request.set_accept(accept);

        return impl_->Call(*impl_->contacts_, &api::v1::ContactService::Stub::RespondToInvite, request);
    }

    auto GrpcClient::CreateChat(
        const std::string &peer_user_id,
        const api::v1::CipherSettings &cipher
    ) -> Result<api::v1::Chat> {
        api::v1::CreateChatRequest request;
        request.set_peer_user_id(peer_user_id);
        *request.mutable_cipher() = cipher;

        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::CreateChat, request);
    }

    auto GrpcClient::ListChats() -> Result<std::vector<api::v1::Chat>> {
        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::ListChats, google::protobuf::Empty{})
            .map([] (const api::v1::ListChatsResponse &response) {
                return std::vector<api::v1::Chat>(response.chats().begin(), response.chats().end());
            });
    }

    auto GrpcClient::DeleteChat(
        const std::string &chat_id
    ) -> Result<> {
        api::v1::DeleteChatRequest request;
        request.set_chat_id(chat_id);

        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::DeleteChat, request);
    }

    auto GrpcClient::JoinChat(
        const std::string &chat_id
    ) -> Result<> {
        api::v1::JoinChatRequest request;
        request.set_chat_id(chat_id);

        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::JoinChat, request);
    }

    auto GrpcClient::LeaveChat(
        const std::string &chat_id,
        bool both
    ) -> Result<> {
        api::v1::LeaveChatRequest request;
        request.set_chat_id(chat_id);
        request.set_both(both);

        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::LeaveChat, request);
    }

    auto GrpcClient::SendPublicKey(
        const std::string &chat_id,
        const std::string &public_key
    ) -> Result<> {
        api::v1::SendPublicKeyRequest request;
        request.set_chat_id(chat_id);
        request.set_public_key(public_key);

        return impl_->Call(*impl_->chats_, &api::v1::ChatService::Stub::SendPublicKey, request);
    }

    auto GrpcClient::Upload(
        const std::string &chat_id,
        const std::string &transfer_id,
        const api::EncryptedData &data,
        const std::function<void(double)> &progress,
        std::stop_token stop
    ) -> Result<> {
        api::TransferWriter writer(chat_id, transfer_id, data);
        grpc::ClientContext context;

        impl_->PrepareContext(context, impl_->config_.upload_timeout);

        std::stop_callback cancel(stop, [&context] {
            context.TryCancel();
        });

        google::protobuf::Empty response;
        auto stream = impl_->transfers_->Upload(&context, &response);

        api::v1::Fragment fragment;
        bool sent = true;
        while (writer.Next(fragment)) {
            if (stop.stop_requested() || !stream->Write(fragment)) {
                sent = false;

                break;
            }

            progress(writer.Progress());
        }

        const bool closed = stream->WritesDone();
        const auto status = stream->Finish();

        if (!status.ok() && stop.stop_requested()) {
            return Fail(ErrorCode::Cancelled, "Передача отменена");
        }

        if (!status.ok()) {
            return tl::make_unexpected(ToError(status));
        }

        if (!sent || !closed) {
            return Fail(ErrorCode::Unavailable, "Передача прервана");
        }

        return {};
    }

    auto GrpcClient::StartListening() -> void {
        if (impl_->notification_stream_.joinable() || impl_->transfer_stream_.joinable()) {
            return;
        }

        impl_->ready_streams_ = 0;

        impl_->notification_stream_ = impl_->Listen<api::v1::Notification>(
            [this] (auto *context) {
                return impl_->notifications_->Subscribe(context, google::protobuf::Empty{});
            },
            &GrpcClient::NotificationReceived
        );
        impl_->transfer_stream_ = impl_->Listen<api::v1::Fragment>(
            [this] (auto *context) {
                return impl_->transfers_->Receive(context, google::protobuf::Empty{});
            },
            &GrpcClient::FragmentReceived
        );
    }

    auto GrpcClient::StopListening() -> void {
        impl_->notification_stream_.request_stop();
        impl_->transfer_stream_.request_stop();

        if (impl_->notification_stream_.joinable()) {
            impl_->notification_stream_.join();
        }

        if (impl_->transfer_stream_.joinable()) {
            impl_->transfer_stream_.join();
        }
    }

    auto GrpcClient::Impl::Dispatch(
        std::stop_token stop,
        std::function<void()> event
    ) -> void {
        while (!stop.stop_requested()) {
            if (pending_.tryAcquire(1, 50)) {
                QMetaObject::invokeMethod(&owner_, [this, stop, event = std::move(event)] {
                    pending_.release();

                    if (!stop.stop_requested()) {
                        event();
                    }
                }, Qt::QueuedConnection);

                return;
            }
        }
    }

    auto GrpcClient::Impl::PrepareContext(
        grpc::ClientContext &context,
        std::optional<std::chrono::seconds> timeout
    ) const -> void {
        if (!token_.empty()) {
            context.AddMetadata(std::string(api::AUTH_METADATA_KEY), api::MakeBearerHeader(token_));
        }

        if (timeout) {
            context.set_deadline(std::chrono::system_clock::now() + *timeout);
        }
    }

} // namespace krypton::client::network
