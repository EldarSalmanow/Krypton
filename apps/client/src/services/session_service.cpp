#include <krypton/client/services/session_service.h>

#include <spdlog/spdlog.h>


namespace krypton::client::services {

    SessionService::SessionService(
        NetworkConfig network,
        std::unique_ptr<repositories::MessageRepository> messages,
        TransferConfig transfers
    ) : auth_(std::move(network)),
        messages_(std::move(messages)),
        config_(transfers) {}

    SessionService::~SessionService() {
        Logout();
    }

    auto SessionService::ReportError(
        const Error &error
    ) -> void {
        if (error.code == ErrorCode::Cancelled) {
            return;
        }

        spdlog::warn("Client operation failed (code {})", static_cast<int>(error.code));

        Q_EMIT ErrorOccurred(error.message);
    }

    template<typename T>
    auto SessionService::Check(
        const Result<T> &result
    ) -> bool {
        if (!result) {
            ReportError(result.error());
        }

        return result.has_value();
    }

    auto SessionService::Register(
        const std::string &address,
        const std::string &login,
        const std::string &password
    ) -> void {
        StartSession(address, auth_.Register(address, login, password));
    }

    auto SessionService::Login(
        const std::string &address,
        const std::string &login,
        const std::string &password
    ) -> void {
        StartSession(address, auth_.Login(address, login, password));
    }

    auto SessionService::StartSession(
        const std::string &address,
        const Result<api::v1::Contact> &account
    ) -> void {
        // TODO: use boost::di for initialization?
        // TODO: rename all slots to form `OnSomething`

        if (!Check(account)) {
            return;
        }

        if (!Check(messages_->Open(address, account->user_id()))) {
            auth_.Logout();

            return;
        }

        auto *grpc = auth_.Client();
        transfers_ = std::make_unique<TransferService>(*grpc, config_);
        contacts_ = std::make_unique<ContactService>(*grpc);
        chats_ = std::make_unique<ChatService>(*grpc, *transfers_);

        connect(transfers_.get(), &TransferService::ErrorOccurred, this, &SessionService::ReportError);
        connect(transfers_.get(), &TransferService::TransfersChanged, this, &SessionService::TransfersChanged);
        connect(transfers_.get(), &TransferService::TransferCompleted, this, &SessionService::OnTransferCompleted);

        connect(contacts_.get(), &ContactService::ErrorOccurred, this, &SessionService::ReportError);
        connect(contacts_.get(), &ContactService::ContactsChanged, this, &SessionService::ContactsChanged);
        connect(contacts_.get(), &ContactService::InviteSent, this, &SessionService::InviteSent);
        connect(contacts_.get(), &ContactService::ContactDeleted, this, [this] { chats_->ListChats(); });

        connect(chats_.get(), &ChatService::ErrorOccurred, this, &SessionService::ReportError);
        connect(chats_.get(), &ChatService::ChatsChanged, this, &SessionService::ChatsChanged);
        connect(chats_.get(), &ChatService::ChatCreated, this, &SessionService::ChatCreated);

        connect(grpc, &network::GrpcClient::StreamsReady, this, &SessionService::OnStreamsReady);
        connect(grpc, &network::GrpcClient::NotificationReceived, this, &SessionService::OnNotificationReceived);
        connect(grpc, &network::GrpcClient::Disconnected, this, [this] (const std::string &reason) {
            spdlog::warn("Connection lost");

            Disconnect();

            Q_EMIT ErrorOccurred(reason);
        });

        Q_EMIT AccountChanged(account->login());

        spdlog::info("Authentication succeeded");

        grpc->StartListening();
    }

    auto SessionService::Contacts() const -> ContactService * {
        return online_ ? contacts_.get() : nullptr;
    }

    auto SessionService::Chats() const -> ChatService * {
        return online_ ? chats_.get() : nullptr;
    }

    auto SessionService::OnStreamsReady() -> void {
        online_ = true;

        Q_EMIT OnlineChanged(true);

        contacts_->ListContacts();

        chats_->OnConnected();
    }

    auto SessionService::Disconnect() -> void {
        online_ = false;

        auth_.Client()->StopListening();

        transfers_->Stop();

        chats_->OnDisconnected();

        Q_EMIT OnlineChanged(false);
    }

    auto SessionService::Logout() -> void {
        if (!auth_.Client()) {
            return;
        }

        Disconnect();
        chats_.reset();
        contacts_.reset();
        transfers_.reset();

        Check(auth_.Logout());
        messages_->Close();

        Q_EMIT ContactsChanged({});
        Q_EMIT ChatsChanged({});
        Q_EMIT AccountChanged({});

        spdlog::info("Signed out");
    }

    auto SessionService::Reconnect() -> void {
        if (!online_ && auth_.Client()) {
            auth_.Client()->StartListening();
        }
    }

    auto SessionService::OnNotificationReceived(
        const api::v1::Notification &event
    ) -> void {
        switch (event.event_case()) {
            case api::v1::Notification::kContactsUpdated: {
                return contacts_->ListContacts();
            }
            case api::v1::Notification::kChatUpdated: {
                return chats_->OnChatUpdated(event.chat_updated());
            }
            case api::v1::Notification::kDhPublicKey: {
                return chats_->OnPublicKeyReceived(event.dh_public_key());
            }
            default: {
                spdlog::warn("Unknown notification type");
            }
        }
    }

    auto SessionService::OnTransferCompleted(
        const TransferId &id,
        const Message &message
    ) -> void {
        const auto saved_result = messages_->Save(id, message);

        if (Check(saved_result) && *saved_result) {
            Q_EMIT MessageSaved(id.chat_id, std::move(**saved_result));
        }
    }

    auto SessionService::LoadMessages(
        const std::string &id,
        std::int64_t before,
        std::uint64_t request
    ) -> void {
        const auto page = messages_->List(id, before);

        if (Check(page)) {
            Q_EMIT MessagesLoaded(request, before, std::move(*page));
        } else {
            Q_EMIT MessagesLoadFailed(request);
        }
    }

    auto SessionService::SendText(
        const std::string &chat_id,
        const std::string &text
    ) -> void {
        const auto *chat = online_ ? chats_->FindChat(chat_id) : nullptr;

        if (!chat || !chat->IsConnected()) {
            Q_EMIT ErrorOccurred("Чат недоступен");

            return;
        }

        const auto send_result = transfers_->Sender().SendText(*chat, text);

        if (!Check(send_result)) {
            return;
        }

        Q_EMIT TextAccepted(chat_id, text);
    }

    auto SessionService::SendFile(
        const std::string &chat_id,
        const std::filesystem::path &path
    ) -> void {
        const auto *chat = online_ ? chats_->FindChat(chat_id) : nullptr;

        if (!chat || !chat->IsConnected()) {
            Q_EMIT ErrorOccurred("Чат недоступен");

            return;
        }

        const auto send_result = transfers_->Sender().SendFile(*chat, path);

        Check(send_result);
    }

    auto SessionService::SaveAttachment(
        const std::string &chat_id,
        std::int64_t row_id,
        const std::filesystem::path &path
    ) -> void {
        const auto export_result = messages_->ExportAttachment(chat_id, row_id, path);

        Check(export_result);
    }

    auto SessionService::CancelTransfer(
        TransferId id
    ) -> void {
        if (transfers_) {
            transfers_->Cancel(id);
        }
    }

} // namespace krypton::client::services
