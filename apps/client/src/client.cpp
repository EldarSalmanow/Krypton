#include <krypton/client/client.h>

#include <krypton/api/cipher.h>
#include <krypton/client/session.h>

#include <algorithm>


namespace krypton::client {

    namespace {

        auto Row(QVariant data) -> QStandardItem * {
            auto *item = new QStandardItem;
            item->setData(std::move(data), Qt::UserRole);
            return item;
        }

        template<typename Enum>
        auto Options(Enum last) -> QVariantList {
            QVariantList items;
            for (int value = 1; value <= last; ++value) {
                const auto label = api::ToString(static_cast<Enum>(value));
                items.append(QVariantMap{
                    {"value", value},
                    {"label", QString::fromLatin1(label.data(), label.size())}
                });
            }
            return items;
        }

    } // namespace

    Client::Client(const QString &history_directory) : session_(new Session(history_directory)) {
        messages_.setItemRoleNames({{Qt::UserRole, "entry"}});
        session_->moveToThread(&worker_);
        connect(&worker_, &QThread::finished, session_, &QObject::deleteLater);

        connect(session_, &Session::AccountChanged, this, [this] (QString login) {
            login_ = std::move(login);
            Q_EMIT AccountChanged();
        });
        connect(session_, &Session::OnlineChanged, this, [this] (bool online) {
            online_ = online;
            Q_EMIT OnlineChanged();
        });
        connect(session_, &Session::Failed, this, [this] (QString reason) {
            error_ = std::move(reason);
            Q_EMIT ErrorChanged();
        });
        connect(session_, &Session::ContactsChanged, this, [this] (QVariantList contacts, QVariantList invites) {
            contacts_ = std::move(contacts);
            invites_ = std::move(invites);
            Q_EMIT ContactsChanged();
        });
        connect(session_, &Session::ChatsChanged, this, [this] (QVariantList chats) {
            chats_ = std::move(chats);
            Q_EMIT ChatsChanged();
            selectChat(Selected());
        });
        connect(session_, &Session::ChatCreated, this, &Client::selectChat);
        connect(session_, &Session::ProgressChanged, this, [this] (QVariantList operations) {
            operations_ = std::move(operations);
            sending_ = std::ranges::any_of(operations_, [] (const QVariant &item) {
                return item.toMap().value("outgoing").toBool();
            });
            Q_EMIT ProgressChanged();
        });
        connect(session_, &Session::MessagesLoaded, this, [this] (QString chat, qint64 before, QVariantList rows, bool has_more) {
            if (chat != Selected()) {
                return;
            }
            if (!before) {
                messages_.removeRows(0, messages_.rowCount());
            }
            QList<QStandardItem *> items;
            for (auto &row : rows) {
                items.append(Row(std::move(row)));
            }
            messages_.invisibleRootItem()->insertRows(0, items);
            has_more_ = has_more;
            loading_ = false;
            Q_EMIT HistoryChanged();
            if (!before) {
                Q_EMIT ScrollToEnd();
            }
        });
        connect(session_, &Session::MessageSaved, this, [this] (QString chat, QVariantMap row) {
            if (chat == Selected()) {
                messages_.appendRow(Row(std::move(row)));
                Q_EMIT ScrollToEnd();
            }
        });

        worker_.start();
    }

    Client::~Client() {
        worker_.quit();
        worker_.wait();
    }

    auto Client::Post(std::function<void(Session &)> command, bool busy) -> void {
        if (busy && busy_) {
            return;
        }
        if (busy) {
            clearError();
            busy_ = true;
            Q_EMIT BusyChanged();
        }

        QMetaObject::invokeMethod(session_, [this, command = std::move(command), busy] {
            session_->Execute([&] { command(*session_); });
            if (busy) {
                QMetaObject::invokeMethod(this, [this] {
                    busy_ = false;
                    Q_EMIT BusyChanged();
                });
            }
        }, Qt::QueuedConnection);
    }

    void Client::authenticate(QString address, QString login, QString password, bool registration) {
        if (login_.isEmpty()) {
            Post([=] (Session &session) { session.Authenticate(address, login, password, registration); });
        }
    }

    void Client::logout() {
        Post([] (Session &session) { session.Logout(); });
    }

    void Client::reconnect() {
        Post([] (Session &session) { session.Reconnect(); });
    }

    void Client::invite(QString login) {
        Post([login] (Session &session) { session.Invite(login); });
    }

    void Client::respond(QString id, bool accept) {
        Post([id, accept] (Session &session) { session.Respond(id, accept); });
    }

    void Client::deleteContact(QString user) {
        Post([user] (Session &session) { session.DeleteContact(user); });
    }

    void Client::createChat(QString user, int algorithm, int mode, int padding) {
        Post([=] (Session &session) { session.CreateChat(user, algorithm, mode, padding); });
    }

    auto Client::Selected() const -> QString {
        return room_.value("id").toString();
    }

    auto Client::FindRoom(const QString &id) const -> QVariantMap {
        for (const auto &item : chats_) {
            const auto chat = item.toMap();
            if (chat.value("id") == id) {
                return chat;
            }
        }
        return {};
    }

    void Client::selectChat(QString chat) {
        const auto previous = Selected();
        room_ = FindRoom(chat);
        Q_EMIT RoomChanged();

        if (previous == Selected()) {
            return;
        }

        messages_.removeRows(0, messages_.rowCount());
        has_more_ = false;
        loading_ = false;
        Q_EMIT HistoryChanged();

        if (!room_.isEmpty()) {
            Load(0);
        }
    }

    void Client::join() {
        Post([id = Selected()] (Session &session) { session.JoinChat(id); });
    }

    void Client::leave(bool both) {
        Post([id = Selected(), both] (Session &session) { session.LeaveChat(id, both); });
    }

    void Client::deleteChat() {
        Post([id = Selected()] (Session &session) { session.DeleteChat(id); });
    }

    auto Client::Load(qint64 before) -> void {
        loading_ = true;
        Q_EMIT HistoryChanged();
        Post([id = Selected(), before] (Session &session) { session.LoadMessages(id, before); }, false);
    }

    void Client::loadMore() {
        if (has_more_ && !loading_ && messages_.rowCount() > 0) {
            Load(messages_.item(0)->data(Qt::UserRole).toMap().value("row").toLongLong());
        }
    }

    void Client::sendText(QString text) {
        if (!text.trimmed().isEmpty()) {
            Post([id = Selected(), text] (Session &session) { session.Send(id, {{}, text.toUtf8()}); });
        }
    }

    void Client::sendFile(QUrl file) {
        if (file.isLocalFile()) {
            Post([id = Selected(), file] (Session &session) { session.Send(id, {}, file); });
        }
    }

    void Client::exportFile(qint64 row, QUrl file) {
        Post([id = Selected(), row, file] (Session &session) { session.ExportFile(id, row, file); });
    }

    void Client::cancel(QString tag) {
        Post([tag] (Session &session) { session.Cancel(tag); }, false);
    }

    void Client::clearError() {
        error_.clear();
        Q_EMIT ErrorChanged();
    }

    auto Client::Algorithms() const -> QVariantList {
        return Options(wire::CipherAlgorithm_MAX);
    }

    auto Client::Modes() const -> QVariantList {
        return Options(wire::CipherMode_MAX);
    }

    auto Client::Paddings() const -> QVariantList {
        return Options(wire::PaddingMode_MAX);
    }

} // namespace krypton::client
