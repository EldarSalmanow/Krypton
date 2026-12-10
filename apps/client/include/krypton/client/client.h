#pragma once

#include <krypton/client/gateway.h>
#include <krypton/client/storage.h>
#include <krypton/client/transfers.h>

#include <QStandardItemModel>

namespace krypton::client {

    class Client final : public QObject {
        Q_OBJECT
        Q_PROPERTY(QString login READ Login NOTIFY AccountChanged)
        Q_PROPERTY(QString selected READ Selected NOTIFY SelectionChanged)
        Q_PROPERTY(QVariantMap room READ Room NOTIFY RoomChanged)
        Q_PROPERTY(QVariantList contacts READ Contacts NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList invites READ Invites NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList chats READ Chats NOTIFY ChatsChanged)
        Q_PROPERTY(QAbstractItemModel *messages READ Messages CONSTANT)
        Q_PROPERTY(QVariantList algorithms READ Algorithms CONSTANT)
        Q_PROPERTY(QVariantList modes READ Modes CONSTANT)
        Q_PROPERTY(QVariantList paddings READ Paddings CONSTANT)
        Q_PROPERTY(QVariantMap upload READ Upload NOTIFY ProgressChanged)
        Q_PROPERTY(QVariantMap download READ Download NOTIFY ProgressChanged)
        Q_PROPERTY(bool online READ Online NOTIFY OnlineChanged)
        Q_PROPERTY(bool ready READ Ready NOTIFY ReadyChanged)
        Q_PROPERTY(bool busy READ Busy NOTIFY BusyChanged)
        Q_PROPERTY(QString error READ Error NOTIFY ErrorChanged)

    public:
        Client();
        ~Client() override;

        auto Login() const -> QString { return login_; }
        auto Selected() const -> QString { return selected_; }
        auto Room() const -> QVariantMap;
        auto Contacts() const -> QVariantList { return contacts_; }
        auto Invites() const -> QVariantList { return invites_; }
        auto Chats() const -> QVariantList;
        auto Messages() -> QAbstractItemModel * { return &messages_; }
        auto Algorithms() const -> QVariantList;
        auto Modes() const -> QVariantList;
        auto Paddings() const -> QVariantList;
        auto Upload() const -> QVariantMap { return transfers_.Upload(); }
        auto Download() const -> QVariantMap { return transfers_.Download(); }
        auto Online() const -> bool { return online_; }
        auto Ready() const -> bool;
        auto Busy() const -> bool { return busy_; }
        auto Error() const -> QString { return error_; }

        Q_INVOKABLE void authenticate(QString address, QString login, QString password, bool registration);
        Q_INVOKABLE void logout();
        Q_INVOKABLE void reconnect();
        Q_INVOKABLE void invite(QString login);
        Q_INVOKABLE void respond(QString id, bool accept);
        Q_INVOKABLE void deleteContact(QString id);
        Q_INVOKABLE void createChat(QString user, int algorithm, int mode, int padding);
        Q_INVOKABLE void selectChat(QString chat);
        Q_INVOKABLE void join();
        Q_INVOKABLE void leave(bool both);
        Q_INVOKABLE void deleteChat();
        Q_INVOKABLE void sendText(QString text);
        Q_INVOKABLE void sendFile(QUrl file);
        Q_INVOKABLE void exportFile(QString id, QUrl file);
        Q_INVOKABLE void cancelUpload();
        Q_INVOKABLE void cancelDownload();
        Q_INVOKABLE void clearError();

    signals:
        void AccountChanged();
        void SelectionChanged();
        void RoomChanged();
        void ContactsChanged();
        void ChatsChanged();
        void OnlineChanged();
        void ReadyChanged();
        void BusyChanged();
        void ProgressChanged();
        void ErrorChanged();

    private:
        template<typename Work, typename Done>
        auto RunAsync(QThreadPool &pool, Work work, Done done, bool busy = false) -> void;

        auto Act(std::function<void(Gateway &)> work, std::function<void()> done = {}) -> void;
        auto Listen() -> void;
        auto Receive(const wire::ServerEvent &event) -> void;
        auto Refresh() -> void;
        auto Apply(const wire::ListContactsResponse &contacts, const wire::ListChatsResponse &chats) -> void;
        auto Offer(const std::string &chat) -> void;
        auto Forget(const std::string &chat) -> void;
        auto Resolve(const std::string &chat) const -> std::optional<Transfers::Cipher>;
        auto Send(Codec::Message message, QUrl file = {}) -> void;
        auto Save(QString chat, QString id, bool outgoing, Codec::Message message) -> void;
        auto SetError(QString error) -> void;
        auto SetOnline(bool online) -> void;

        Keyring keys_;
        Transfers transfers_;
        Storage storage_;
        QThreadPool workers_;
        std::shared_ptr<Gateway> gateway_;
        std::map<std::string, wire::Chat> rooms_;
        QStandardItemModel messages_;
        QVariantList contacts_, invites_;
        QString login_, owner_, selected_, error_;
        unsigned generation_ = 0, selection_ = 0;
        bool busy_ = false, online_ = false, refreshing_ = false, refresh_pending_ = false;
    };

}
