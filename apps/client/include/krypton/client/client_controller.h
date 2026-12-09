#pragma once

#include <krypton/client/sessions/key_exchange_manager.h>
#include <krypton/client/transfers/transfer_manager.h>

#include <chat.pb.h>
#include <QObject>
#include <QStandardItemModel>
#include <QThreadPool>

namespace krypton::client {

    class GrpcGateway;
    class HistoryStore;

    class ClientController final : public QObject {
        Q_OBJECT
        Q_PROPERTY(QString login READ Login NOTIFY AuthChanged)
        Q_PROPERTY(QString chatId READ ChatId NOTIFY ChatChanged)
        Q_PROPERTY(QVariantMap room READ Room NOTIFY ChatChanged)
        Q_PROPERTY(QVariantList contacts READ Contacts NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList requests READ Requests NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList chats READ Chats NOTIFY ChatsChanged)
        Q_PROPERTY(QAbstractItemModel *messages READ Messages CONSTANT)
        Q_PROPERTY(QString error READ Error NOTIFY ErrorChanged)
        Q_PROPERTY(bool busy READ Busy NOTIFY BusyChanged)
        Q_PROPERTY(bool ready READ Ready NOTIFY ReadyChanged)
        Q_PROPERTY(QVariantMap upload READ Upload NOTIFY ProgressChanged)
        Q_PROPERTY(QVariantMap download READ Download NOTIFY ProgressChanged)

    public:
        ClientController();
        ~ClientController() override;

        auto Login() const -> QString { return login_; }
        auto ChatId() const -> QString { return chat_; }
        auto Room() const -> QVariantMap;
        auto Contacts() const -> QVariantList { return contacts_; }
        auto Requests() const -> QVariantList { return requests_; }
        auto Chats() const -> QVariantList { return chats_; }
        auto Messages() -> QAbstractItemModel * { return &messages_; }
        auto Error() const -> QString { return error_; }
        auto Busy() const -> bool { return actions_ != 0; }
        auto Ready() const -> bool;
        auto Upload() const -> QVariantMap { return transfers_.Upload(); }
        auto Download() const -> QVariantMap { return transfers_.Download(); }

        Q_INVOKABLE void authenticate(QString address, QString login, QString password, bool registration);
        Q_INVOKABLE void logout();
        Q_INVOKABLE void reconnect();
        Q_INVOKABLE void requestContact(QString target);
        Q_INVOKABLE void respond(QString id, bool accept);
        Q_INVOKABLE void removeContact(QString id);
        Q_INVOKABLE void createChat(QString peer, int algorithm, int mode, int padding);
        Q_INVOKABLE void selectChat(QString id);
        Q_INVOKABLE void setConnected(bool connected);
        Q_INVOKABLE void closeChat();
        Q_INVOKABLE void disconnectBoth();
        Q_INVOKABLE void sendText(QString text);
        Q_INVOKABLE void sendFile(QUrl file);
        Q_INVOKABLE void exportFile(QString id, QUrl path);
        Q_INVOKABLE void cancelUpload() { transfers_.CancelUpload(); }
        Q_INVOKABLE void cancelDownload() { transfers_.CancelDownload(); }
        Q_INVOKABLE void clearError() { SetError({}); }

    signals:
        void AuthChanged();
        void ChatChanged();
        void ChatsChanged();
        void ContactsChanged();
        void ErrorChanged();
        void BusyChanged();
        void ReadyChanged();
        void ProgressChanged();

    private:
        template<typename Work, typename Done>
        auto RunAsync(Work work, Done done, bool foreground = true, QThreadPool *pool = nullptr) -> void;

        auto Act(std::function<void(GrpcGateway &)> action, std::function<void()> success = {}) -> void;
        auto StartStream() -> void;
        auto Refresh() -> void;
        auto UpdateRooms(const api::v1::ActiveChatsResponse &response) -> void;
        auto Receive(const api::v1::ServerEvent &event) -> void;
        auto SyncKey(const QString &chat) -> void;
        auto Drop(const QString &chat) -> void;
        auto Resolve(const QString &chat) const -> std::optional<TransferManager::Cipher>;
        auto Leave(bool both) -> void;
        auto Send(Message message, QUrl file = {}) -> void;
        auto Save(const QString &chat, const QString &id, bool outgoing, const Message &message) -> void;
        auto SetError(const QString &error) -> void;

        std::unique_ptr<HistoryStore> history_;
        QStandardItemModel messages_;
        KeyExchangeManager keys_;
        TransferManager transfers_;
        QThreadPool work_;
        std::shared_ptr<GrpcGateway> gateway_;
        QHash<QString, api::v1::ChatSessionInfo> rooms_;
        QVariantList contacts_, requests_, chats_;
        QString user_, login_, chat_, error_;
        unsigned generation_ = 0;
        int actions_ = 0;
        bool listening_ = false, refreshing_ = false, refresh_pending_ = false;
    };
}
