#pragma once

#include <QStandardItemModel>
#include <QThread>
#include <QUrl>

#include <functional>


namespace krypton::client {

    class Session;

    class Client final : public QObject {
        Q_OBJECT
        Q_PROPERTY(QString login MEMBER login_ NOTIFY AccountChanged)
        Q_PROPERTY(bool online MEMBER online_ NOTIFY OnlineChanged)
        Q_PROPERTY(bool busy MEMBER busy_ NOTIFY BusyChanged)
        Q_PROPERTY(QString error MEMBER error_ NOTIFY ErrorChanged)

        Q_PROPERTY(QVariantList contacts MEMBER contacts_ NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList invites MEMBER invites_ NOTIFY ContactsChanged)
        Q_PROPERTY(QVariantList chats MEMBER chats_ NOTIFY ChatsChanged)
        Q_PROPERTY(QVariantMap room MEMBER room_ NOTIFY RoomChanged)
        Q_PROPERTY(QAbstractItemModel *messages READ Messages CONSTANT)
        Q_PROPERTY(bool hasMore MEMBER has_more_ NOTIFY HistoryChanged)
        Q_PROPERTY(bool loading MEMBER loading_ NOTIFY HistoryChanged)
        Q_PROPERTY(QVariantList operations MEMBER operations_ NOTIFY ProgressChanged)
        Q_PROPERTY(bool sending MEMBER sending_ NOTIFY ProgressChanged)

        Q_PROPERTY(QVariantList algorithms READ Algorithms CONSTANT)
        Q_PROPERTY(QVariantList modes READ Modes CONSTANT)
        Q_PROPERTY(QVariantList paddings READ Paddings CONSTANT)

    public:
        explicit Client(const QString &history_directory = {});
        ~Client() override;

        auto Messages() -> QAbstractItemModel * { return &messages_; }
        auto Algorithms() const -> QVariantList;
        auto Modes() const -> QVariantList;
        auto Paddings() const -> QVariantList;

        Q_INVOKABLE void authenticate(QString address, QString login, QString password, bool registration);
        Q_INVOKABLE void logout();
        Q_INVOKABLE void reconnect();

        Q_INVOKABLE void invite(QString login);
        Q_INVOKABLE void respond(QString id, bool accept);
        Q_INVOKABLE void deleteContact(QString user);

        Q_INVOKABLE void createChat(QString user, int algorithm, int mode, int padding);
        Q_INVOKABLE void selectChat(QString chat);
        Q_INVOKABLE void join();
        Q_INVOKABLE void leave(bool both);
        Q_INVOKABLE void deleteChat();

        Q_INVOKABLE void loadMore();
        Q_INVOKABLE void sendText(QString text);
        Q_INVOKABLE void sendFile(QUrl file);
        Q_INVOKABLE void exportFile(qint64 row, QUrl file);
        Q_INVOKABLE void cancel(QString tag);
        Q_INVOKABLE void clearError();

    Q_SIGNALS:
        void AccountChanged();
        void OnlineChanged();
        void BusyChanged();
        void ErrorChanged();
        void ContactsChanged();
        void ChatsChanged();
        void RoomChanged();
        void HistoryChanged();
        void ProgressChanged();
        void ScrollToEnd();

    private:
        auto Post(std::function<void(Session &)> command, bool busy = true) -> void;
        auto Selected() const -> QString;
        auto FindRoom(const QString &id) const -> QVariantMap;
        auto Load(qint64 before) -> void;

        QThread worker_;
        Session *session_;
        QStandardItemModel messages_;
        QString login_, error_;
        QVariantList contacts_, invites_, chats_, operations_;
        QVariantMap room_;
        bool busy_ = false, online_ = false, sending_ = false;
        bool loading_ = false, has_more_ = false;
    };

} // namespace krypton::client
