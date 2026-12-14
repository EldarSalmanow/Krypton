#pragma once

#include <krypton/api/transfer.h>

#include <auth.grpc.pb.h>
#include <chat.grpc.pb.h>
#include <contact.grpc.pb.h>
#include <notification.grpc.pb.h>
#include <transfer.grpc.pb.h>

#include <QObject>
#include <QSemaphore>

#include <functional>
#include <thread>


namespace krypton::client {

    class Gateway final : public QObject {
        Q_OBJECT

    public:
        explicit Gateway(const std::string &address);
        ~Gateway() override;

        auto Register(const std::string &login, const std::string &password) -> api::v1::AuthResponse;
        auto Login(const std::string &login, const std::string &password) -> api::v1::AuthResponse;
        auto Logout() -> void;

        auto ListContacts() -> api::v1::ListContactsResponse;
        auto CreateInvite(const std::string &login) -> void;
        auto RespondToInvite(const std::string &id, bool accept) -> void;
        auto DeleteContact(const std::string &user) -> void;

        auto ListChats() -> api::v1::ListChatsResponse;
        auto CreateChat(const std::string &user, const api::v1::CipherSettings &settings) -> api::v1::Chat;
        auto JoinChat(const std::string &chat) -> void;
        auto LeaveChat(const std::string &chat, bool both) -> void;
        auto DeleteChat(const std::string &chat) -> void;
        auto SendPublicKey(const std::string &chat, const std::string &key) -> bool;

        auto Upload(
            const std::string &chat,
            const std::string &id,
            const api::EncryptedData &data,
            const std::function<void(double)> &progress,
            std::stop_token stop
        ) -> void;

        auto StartListening() -> void;
        auto StopListening() -> void;

    Q_SIGNALS:
        void Ready();
        void Disconnected(QString reason);
        void NotificationReceived(const api::v1::Notification &notification);
        void FragmentReceived(const api::v1::Fragment &fragment);

    private:
        auto Authorize(grpc::ClientContext &context) const -> void;
        auto Prepare(grpc::ClientContext &context) const -> void;
        auto Post(std::stop_token stop, std::function<void()> event) -> void;
        auto StreamReady(grpc::ClientContext &context, std::stop_token stop) -> void;
        auto StreamClosed(const grpc::Status &status, std::stop_token stop) -> void;

        std::unique_ptr<api::v1::AuthService::Stub> auth_;
        std::unique_ptr<api::v1::ContactService::Stub> contacts_;
        std::unique_ptr<api::v1::ChatService::Stub> chats_;
        std::unique_ptr<api::v1::NotificationService::Stub> notifications_;
        std::unique_ptr<api::v1::TransferService::Stub> transfers_;
        std::string token_;

        std::jthread notification_stream_;
        std::jthread transfer_stream_;
        QSemaphore pending_{16};
        int ready_ = 0;
    };

} // namespace krypton::client
