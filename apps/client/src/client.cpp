#include <krypton/client/client.h>

#include <krypton/api/protocol.h>

#include <type_traits>
#include <utility>

namespace krypton::client {

    namespace {
        auto RoomRow(const wire::Chat &chat) -> QVariantMap {
            const auto summary = api::FormatCipherSummary(chat.cipher());
            return {
                {"id", QString::fromStdString(chat.id())},
                {"peer", QString::fromStdString(chat.peer_login())},
                {"cipher", QString::fromStdString(summary)},
                {"connected", chat.connected()}
            };
        }

        auto MessageRow(QVariant row) -> QStandardItem * {
            auto *item = new QStandardItem;
            item->setData(std::move(row), Qt::UserRole);
            return item;
        }

        template<typename Enum>
        auto Options(int last) -> QVariantList {
            QVariantList items;
            for (int value = 1; value <= last; ++value) {
                const auto label = api::ToString(static_cast<Enum>(value));
                items.append(QVariantMap{{"value", value}, {"label", QString::fromLatin1(label.data(), label.size())}});
            }
            return items;
        }
    }

    Client::Client() : transfers_([this](const auto &chat) { return Resolve(chat); }) {
        workers_.setMaxThreadCount(1);
        messages_.setItemRoleNames({{Qt::UserRole, "entry"}});
        connect(&transfers_, &Transfers::ProgressChanged, this, &Client::ProgressChanged);
        connect(&transfers_, &Transfers::Completed, this, &Client::Save);
        connect(&transfers_, &Transfers::Failed, this, &Client::SetError);
    }

    Client::~Client() {
        if (gateway_) {
            gateway_->Stop();
        }
        transfers_.Clear();
        workers_.waitForDone();
    }

    template<typename Work, typename Done>
    auto Client::RunAsync(QThreadPool &pool, Work work, Done done, bool busy) -> void {
        using Value = std::invoke_result_t<Work &>;
        using Result = std::conditional_t<std::is_void_v<Value>, bool, Value>;

        if (busy) {
            busy_ = true;
            emit BusyChanged();
        }
        pool.start([this, generation = generation_, work = std::move(work), done = std::move(done), busy]() mutable {
            std::optional<Result> result;
            QString error;
            try {
                if constexpr (std::is_void_v<Value>) {
                    work();
                    result = true;
                } else {
                    result.emplace(work());
                }
            } catch (const std::exception &failure) {
                error = QString::fromUtf8(failure.what());
            }
            QMetaObject::invokeMethod(this, [this, generation, done = std::move(done), result = std::move(result), error, busy]() mutable {
                if (generation != generation_) {
                    return;
                }
                if (busy) {
                    busy_ = false;
                    emit BusyChanged();
                }
                if (!error.isEmpty()) {
                    SetError(error);
                }
                try {
                    done(std::move(result));
                } catch (const std::exception &failure) {
                    SetError(QString::fromUtf8(failure.what()));
                }
            }, Qt::QueuedConnection);
        });
    }

    auto Client::SetError(QString error) -> void {
        if (error_ != error) {
            error_ = std::move(error);
            emit ErrorChanged();
        }
    }

    auto Client::SetOnline(bool online) -> void {
        if (online_ != online) {
            online_ = online;
            emit OnlineChanged();
            emit ReadyChanged();
        }
    }

    void Client::authenticate(QString address, QString login, QString password, bool registration) {
        if (gateway_ || busy_) {
            return;
        }
        address = address.trimmed();
        login = login.trimmed();
        if (address.isEmpty() || !api::IsValidLogin(login.toStdString()) || !api::IsValidPassword(password.toStdString())) {
            SetError(QStringLiteral("Проверь адрес, логин и пароль"));
            return;
        }
        clearError();
        RunAsync(workers_, [address, login, password, registration] {
            auto gateway = std::make_shared<Gateway>(address.toStdString());
            auto account = gateway->Login(login.toStdString(), password.toStdString(), registration);
            return std::pair{std::move(gateway), std::move(account)};
        }, [this, address](auto result) {
            if (result) {
                gateway_ = std::move(result->first);
                login_ = QString::fromStdString(result->second.login());
                owner_ = address + '\n' + QString::fromStdString(result->second.user_id());
                emit AccountChanged();
                Listen();
                Refresh();
            }
        }, true);
    }

    void Client::logout() {
        auto gateway = std::exchange(gateway_, {});
        if (!gateway) {
            return;
        }
        gateway->Stop();
        workers_.start([gateway] {
            try {
                gateway->Logout();
            } catch (const std::exception &) {
                // The local session is already closed.
            }
        });

        ++generation_;
        busy_ = refreshing_ = refresh_pending_ = false;
        SetOnline(false);
        transfers_.Clear();
        keys_.Clear();
        rooms_.clear();
        contacts_.clear();
        invites_.clear();
        login_.clear();
        owner_.clear();
        selectChat({});
        clearError();
        emit AccountChanged();
        emit BusyChanged();
        emit ChatsChanged();
        emit ContactsChanged();
    }

    void Client::reconnect() {
        if (gateway_ && !online_) {
            clearError();
            Listen();
            Refresh();
        }
    }

    auto Client::Listen() -> void {
        gateway_->Listen([this](std::stop_token stop, Gateway::Event event) {
            QMetaObject::invokeMethod(this, [this, stop, event = std::move(event)] {
                if (stop.stop_requested()) {
                    return;
                }
                try {
                    if (const auto *message = std::get_if<wire::ServerEvent>(&event)) {
                        Receive(*message);
                    } else if (const auto *error = std::get_if<std::string>(&event)) {
                        SetOnline(false);
                        transfers_.Clear();
                        keys_.Clear();
                        SetError(QString::fromStdString(*error));
                    } else {
                        SetOnline(true);
                        for (const auto &[id, room] : rooms_) {
                            if (room.connected()) {
                                Offer(id);
                            }
                        }
                    }
                } catch (const std::exception &failure) {
                    SetError(QString::fromUtf8(failure.what()));
                }
            }, Qt::QueuedConnection);
        });
    }

    auto Client::Refresh() -> void {
        if (!gateway_) {
            return;
        }
        if (std::exchange(refreshing_, true)) {
            refresh_pending_ = true;
            return;
        }
        RunAsync(workers_, [gateway = gateway_] {
            return std::pair{gateway->Contacts(), gateway->Chats()};
        }, [this](auto result) {
            refreshing_ = false;
            if (std::exchange(refresh_pending_, false)) {
                Refresh();
            }
            if (result) {
                Apply(result->first, result->second);
            }
        });
    }

    auto Client::Apply(const wire::ListContactsResponse &contacts, const wire::ListChatsResponse &chats) -> void {
        QVariantList people, requests;
        for (const auto &contact : contacts.contacts()) {
            people.append(QVariantMap{{"id", QString::fromStdString(contact.user_id())},
                                       {"login", QString::fromStdString(contact.login())}});
        }
        for (const auto &invite : contacts.invites()) {
            requests.append(QVariantMap{{"id", QString::fromStdString(invite.id())},
                                         {"login", QString::fromStdString(invite.from_login())}});
        }
        if (people != contacts_ || requests != invites_) {
            contacts_ = std::move(people);
            invites_ = std::move(requests);
            emit ContactsChanged();
        }

        const auto selected = Room();
        const auto rows = Chats();
        const auto old = std::exchange(rooms_, {});
        for (const auto &room : chats.chats()) {
            rooms_.emplace(room.id(), room);
        }
        for (const auto &[id, room] : old) {
            const auto current = rooms_.find(id);
            if (current == rooms_.end() || (room.connected() && !current->second.connected())) {
                Forget(id);
            }
        }
        for (const auto &[id, room] : rooms_) {
            const auto previous = old.find(id);
            if (room.connected() && (previous == old.end() || !previous->second.connected())) {
                Offer(id);
            }
        }
        if (rows != Chats()) {
            emit ChatsChanged();
        }
        if (!selected_.isEmpty() && !rooms_.contains(selected_.toStdString())) {
            selectChat({});
        } else if (selected != Room()) {
            emit RoomChanged();
        }
        emit ReadyChanged();
        transfers_.Resume();
    }

    auto Client::Receive(const wire::ServerEvent &event) -> void {
        if (event.has_contacts_changed()) {
            Refresh();
        } else if (event.has_chat_event()) {
            const auto &chat = event.chat_event();
            switch (chat.type()) {
                case wire::ChatEvent::PEER_JOINED:
                    Offer(chat.chat_id());
                    break;
                case wire::ChatEvent::PEER_LEFT:
                case wire::ChatEvent::CHAT_DELETED:
                    Forget(chat.chat_id());
                    break;
                default:
                    break;
            }
            Refresh();
        } else if (event.has_dh_key()) {
            const auto &key = event.dh_key();
            const auto previous = keys_.Find(key.chat_id());
            if (keys_.Receive(key.chat_id(), key.public_key())) {
                if (previous) {
                    transfers_.Forget(key.chat_id());
                }
                Offer(key.chat_id());
            }
            transfers_.Resume();
            emit ReadyChanged();
        } else if (event.has_cipher_fragment()) {
            transfers_.Receive(event.cipher_fragment());
        }
    }

    auto Client::Offer(const std::string &chat) -> void {
        if (!online_) {
            return;
        }
        if (const auto offer = keys_.Offer(chat)) {
            RunAsync(workers_, [gateway = gateway_, chat, key = *offer] {
                return gateway->SendKey(chat, key);
            }, [this, chat, key = *offer](auto result) {
                if (keys_.Sent(chat, key, result.value_or(false))) {
                    Offer(chat);
                }
                transfers_.Resume();
                emit ReadyChanged();
            });
        }
    }

    auto Client::Forget(const std::string &chat) -> void {
        keys_.Forget(chat);
        transfers_.Forget(chat);
        emit ReadyChanged();
    }

    auto Client::Act(std::function<void(Gateway &)> work, std::function<void()> done) -> void {
        if (!gateway_ || busy_) {
            return;
        }
        clearError();
        RunAsync(workers_, [gateway = gateway_, work = std::move(work)] { work(*gateway); },
                 [this, done = std::move(done)](auto result) {
            if (result) {
                if (done) {
                    done();
                }
                Refresh();
            }
        }, true);
    }

    void Client::invite(QString login) {
        login = login.trimmed();
        if (!api::IsValidLogin(login.toStdString())) {
            SetError(QStringLiteral("Некорректный логин"));
            return;
        }
        Act([login = login.toStdString()](auto &gateway) { gateway.Invite(login); });
    }

    void Client::respond(QString id, bool accept) {
        Act([id = id.toStdString(), accept](auto &gateway) { gateway.Respond(id, accept); });
    }

    void Client::deleteContact(QString id) {
        Act([id = id.toStdString()](auto &gateway) { gateway.DeleteContact(id); });
    }

    void Client::createChat(QString user, int algorithm, int mode, int padding) {
        if (!gateway_ || busy_) {
            return;
        }
        wire::CipherSettings cipher;
        cipher.set_algorithm(static_cast<wire::CipherAlgorithm>(algorithm));
        cipher.set_mode(static_cast<wire::CipherMode>(mode));
        cipher.set_padding(static_cast<wire::PaddingMode>(padding));
        if (!api::IsValidCipherSettings(cipher)) {
            SetError(QStringLiteral("Выбери настройки шифрования"));
            return;
        }
        clearError();
        RunAsync(workers_, [gateway = gateway_, user = user.toStdString(), cipher] {
            return gateway->Create(user, cipher);
        }, [this](auto room) {
            if (room) {
                const auto id = room->id();
                rooms_.insert_or_assign(id, std::move(*room));
                emit ChatsChanged();
                selectChat(QString::fromStdString(id));
                Refresh();
            }
        }, true);
    }

    void Client::selectChat(QString chat) {
        if (chat == selected_) {
            return;
        }
        selected_ = std::move(chat);
        ++selection_;
        messages_.removeRows(0, messages_.rowCount());
        if (!selected_.isEmpty()) {
            RunAsync(storage_.Worker(), [this, owner = owner_, chat = selected_] {
                return storage_.Load(owner, chat);
            }, [this, selection = selection_](auto rows) {
                if (rows && selection == selection_) {
                    QList<QStandardItem *> items;
                    for (auto &row : *rows) {
                        items.append(MessageRow(std::move(row)));
                    }
                    messages_.invisibleRootItem()->appendRows(items);
                }
            });
        }
        emit SelectionChanged();
        emit RoomChanged();
        emit ReadyChanged();
    }

    void Client::join() {
        if (!selected_.isEmpty() && online_) {
            Act([chat = selected_.toStdString()](auto &gateway) { gateway.Join(chat); });
        }
    }

    void Client::leave(bool both) {
        if (!selected_.isEmpty()) {
            Act([chat = selected_.toStdString(), both](auto &gateway) { gateway.Leave(chat, both); },
                [this, chat = selected_.toStdString()] { Forget(chat); });
        }
    }

    void Client::deleteChat() {
        if (!selected_.isEmpty()) {
            Act([chat = selected_.toStdString()](auto &gateway) { gateway.DeleteChat(chat); },
                [this, chat = selected_.toStdString()] { Forget(chat); });
        }
    }

    auto Client::Resolve(const std::string &chat) const -> std::optional<Transfers::Cipher> {
        const auto room = rooms_.find(chat);
        if (!online_ || room == rooms_.end()) {
            return std::nullopt;
        }
        return Transfers::Cipher{room->second.cipher(), room->second.connected() ? keys_.Find(chat) : nullptr};
    }

    auto Client::Ready() const -> bool {
        const auto cipher = Resolve(selected_.toStdString());
        return cipher && cipher->key;
    }

    auto Client::Send(Codec::Message message, QUrl file) -> void {
        const auto chat = selected_.toStdString();
        if (const auto cipher = Resolve(chat); cipher && cipher->key) {
            clearError();
            transfers_.Send(gateway_, chat, *cipher, std::move(message), std::move(file));
        }
    }

    void Client::sendText(QString text) {
        if (!text.trimmed().isEmpty()) {
            Send({{}, text.toUtf8()});
        }
    }

    void Client::sendFile(QUrl file) {
        if (file.isLocalFile()) {
            Send({}, std::move(file));
        }
    }

    auto Client::Save(QString chat, QString id, bool outgoing, Codec::Message message) -> void {
        const auto selection = selection_;
        RunAsync(storage_.Worker(), [this, owner = owner_, chat, id, outgoing, message = std::move(message)] {
            return storage_.Save(owner, chat, id, outgoing, message);
        }, [this, chat, selection](auto row) {
            if (row && !row->isEmpty() && chat == selected_ && selection == selection_) {
                messages_.appendRow(MessageRow(std::move(*row)));
            }
        });
    }

    void Client::exportFile(QString id, QUrl file) {
        RunAsync(storage_.Worker(), [this, owner = owner_, chat = selected_, id, file] {
            storage_.Export(owner, chat, id, file);
        }, [](auto) {});
    }

    void Client::cancelUpload() { transfers_.CancelUpload(); }
    void Client::cancelDownload() { transfers_.CancelDownload(); }
    void Client::clearError() { SetError({}); }

    auto Client::Chats() const -> QVariantList {
        QVariantList rows;
        for (const auto &[id, room] : rooms_) {
            rows.append(RoomRow(room));
        }
        return rows;
    }

    auto Client::Room() const -> QVariantMap {
        const auto room = rooms_.find(selected_.toStdString());
        return room == rooms_.end() ? QVariantMap{} : RoomRow(room->second);
    }

    auto Client::Algorithms() const -> QVariantList {
        return Options<wire::CipherAlgorithm>(wire::CipherAlgorithm_MAX);
    }

    auto Client::Modes() const -> QVariantList {
        return Options<wire::CipherMode>(wire::CipherMode_MAX);
    }

    auto Client::Paddings() const -> QVariantList {
        return Options<wire::PaddingMode>(wire::PaddingMode_MAX);
    }

}
