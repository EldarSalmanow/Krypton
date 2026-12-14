#pragma once

#include <krypton/client/gateway.h>
#include <krypton/client/history.h>
#include <krypton/client/transfers.h>

#include <map>


namespace krypton::client {

    class Session final : public QObject {
        Q_OBJECT

    public:
        explicit Session(const QString &history_directory);
        ~Session() override;

        auto Execute(const std::function<void()> &command) -> void;
        auto Authenticate(QString address, QString login, QString password, bool registration) -> void;
        auto Logout() -> void;
        auto Reconnect() -> void;

        auto Invite(QString login) -> void;
        auto Respond(QString id, bool accept) -> void;
        auto DeleteContact(QString user) -> void;

        auto CreateChat(QString user, int algorithm, int mode, int padding) -> void;
        auto JoinChat(QString chat) -> void;
        auto LeaveChat(QString chat, bool both) -> void;
        auto DeleteChat(QString chat) -> void;

        auto LoadMessages(QString chat, qint64 before) -> void;
        auto Send(QString chat, Message message, QUrl file = {}) -> void;
        auto ExportFile(QString chat, qint64 row, QUrl file) -> void;
        auto Cancel(QString tag) -> void;

    Q_SIGNALS:
        void AccountChanged(QString login);
        void OnlineChanged(bool online);
        void ContactsChanged(QVariantList contacts, QVariantList invites);
        void ChatsChanged(QVariantList chats);
        void ChatCreated(QString id);
        void MessagesLoaded(QString chat, qint64 before, QVariantList rows, bool has_more);
        void MessageSaved(QString chat, QVariantMap row);
        void ProgressChanged(QVariantList operations);
        void Failed(QString error);

    private:
        auto OnReady() -> void;
        auto FindChat(const std::string &id) -> Chat *;
        auto LoadContacts() -> void;
        auto LoadChats() -> void;
        auto PublishChats() -> void;
        auto HandleNotification(const wire::Notification &notification) -> void;
        auto ExchangeKeys(Chat &chat) -> void;
        auto ResetChat(Chat &chat) -> void;
        auto Disconnect() -> void;

        std::unique_ptr<Gateway> gateway_;
        History history_;
        Transfers transfers_;
        std::map<std::string, Chat> chats_;
        bool online_ = false;
    };

} // namespace krypton::client
