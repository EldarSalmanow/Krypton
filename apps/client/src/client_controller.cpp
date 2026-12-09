#include <krypton/client/client_controller.h>

#include <krypton/client/network/grpc_gateway.h>
#include <krypton/client/storage/history_store.h>

#include <type_traits>
#include <utility>

namespace krypton::client {
    namespace wire = api::v1;
    namespace {
        auto RoomInfo(const wire::ChatSessionInfo &room) -> QVariantMap {
            return {{"id", QString::fromStdString(room.chat_id())}, {"peer", QString::fromStdString(room.peer_login())},
                    {"connected", room.is_connected()}};
        }

        auto Item(QVariant row) -> QStandardItem * {
            auto *item = new QStandardItem;
            item->setData(std::move(row), Qt::UserRole);
            return item;
        }
    }

    ClientController::ClientController()
        : history_(std::make_unique<HistoryStore>()), transfers_([this](const auto &chat) { return Resolve(chat); }) {
        work_.setMaxThreadCount(3);
        messages_.setItemRoleNames({{Qt::UserRole, "item"}});
        connect(&transfers_, &TransferManager::ProgressChanged, this, &ClientController::ProgressChanged);
        connect(&transfers_, &TransferManager::Failed, this, &ClientController::SetError);
        connect(&transfers_, &TransferManager::Completed, this, &ClientController::Save);
    }

    ClientController::~ClientController() {
        if (gateway_) {
            gateway_->StopStream();
        }
        transfers_.Reset();
        work_.waitForDone();
    }

    template<typename Work, typename Done>
    auto ClientController::RunAsync(Work work, Done done, bool foreground, QThreadPool *pool) -> void {
        using Value = std::invoke_result_t<Work &>;
        using Result = std::conditional_t<std::is_void_v<Value>, bool, Value>;
        if (foreground) {
            ++actions_;
            emit BusyChanged();
        }
        (pool ? *pool : work_).start([this, generation = generation_, work = std::move(work),
                                    done = std::move(done), foreground]() mutable {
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
            QMetaObject::invokeMethod(this, [this, generation, done = std::move(done),
                                            result = std::move(result), error, foreground]() mutable {
                if (generation != generation_) {
                    return;
                }
                if (foreground) {
                    --actions_;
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

    auto ClientController::SetError(const QString &error) -> void {
        if (error_ != error) {
            error_ = error;
            emit ErrorChanged();
        }
    }

    void ClientController::authenticate(QString address, QString login, QString password, bool registration) {
        if (gateway_ || Busy()) {
            return;
        }
        clearError();
        address = address.trimmed();
        RunAsync([address, login, password, registration] {
            auto gateway = std::make_shared<GrpcGateway>(address.toStdString());
            auto auth = gateway->Authenticate(login.trimmed().toStdString(), password.toStdString(), registration);
            return std::pair{std::move(gateway), std::move(auth)};
        }, [this, address](auto result) {
            if (result) {
                gateway_ = std::move(result->first);
                login_ = QString::fromStdString(result->second.login());
                user_ = address + '\n' + QString::fromStdString(result->second.user_id());
                StartStream();
                Refresh();
                emit AuthChanged();
            }
        });
    }

    void ClientController::logout() {
        if (auto gateway = std::exchange(gateway_, {})) {
            gateway->StopStream();
            work_.start([gateway] { try { gateway->Logout(); } catch (const std::exception &) {} });
        }
        ++generation_;
        listening_ = refreshing_ = refresh_pending_ = false;
        actions_ = 0;
        transfers_.Reset();
        keys_.Clear();
        rooms_.clear();
        contacts_.clear();
        requests_.clear();
        chats_.clear();
        chat_.clear();
        login_.clear();
        user_.clear();
        messages_.removeRows(0, messages_.rowCount());
        clearError();
        emit AuthChanged();
        emit BusyChanged();
        emit ContactsChanged();
        emit ChatsChanged();
        emit ChatChanged();
        emit ReadyChanged();
    }

    auto ClientController::Act(std::function<void(GrpcGateway &)> action, std::function<void()> success) -> void {
        if (gateway_) {
            RunAsync([gateway = gateway_, action = std::move(action)] { action(*gateway); },
                [this, success = std::move(success)](auto result) {
                    if (result) {
                        if (success) {
                            success();
                        }
                        Refresh();
                    }
                });
        }
    }

    auto ClientController::Refresh() -> void {
        if (!gateway_ || std::exchange(refreshing_, true)) {
            refresh_pending_ = static_cast<bool>(gateway_);
            return;
        }
        RunAsync([gateway = gateway_] { return std::pair{gateway->Contacts(), gateway->Chats()}; }, [this](auto result) {
            refreshing_ = false;
            if (std::exchange(refresh_pending_, false)) {
                Refresh();
            }
            if (!result) {
                return;
            }
            QVariantList contacts, requests;
            for (const auto &contact : result->first.contacts()) {
                contacts.append(QVariantMap{{"id", QString::fromStdString(contact.user_id())},
                                           {"login", QString::fromStdString(contact.login())}});
            }
            for (const auto &request : result->first.incoming_requests()) {
                requests.append(QVariantMap{{"id", QString::fromStdString(request.request_id())},
                                           {"login", QString::fromStdString(request.from_login())}});
            }
            if (contacts != contacts_ || requests != requests_) {
                contacts_ = std::move(contacts);
                requests_ = std::move(requests);
                emit ContactsChanged();
            }
            UpdateRooms(result->second);
        }, false);
    }

    auto ClientController::UpdateRooms(const wire::ActiveChatsResponse &response) -> void {
        const auto selected = Room();
        auto old = std::exchange(rooms_, {});
        QVariantList chats;
        for (const auto &room : response.chats()) {
            rooms_.insert(QString::fromStdString(room.chat_id()), room);
            chats.append(RoomInfo(room));
        }
        for (auto it = old.cbegin(); it != old.cend(); ++it) {
            const auto room = rooms_.constFind(it.key());
            if (room == rooms_.cend() || (it->is_connected() && !room->is_connected())) {
                Drop(it.key());
            }
        }
        for (auto it = rooms_.cbegin(); it != rooms_.cend(); ++it) {
            const auto previous = old.constFind(it.key());
            if (it->is_connected() && (previous == old.cend() || !previous->is_connected())) {
                SyncKey(it.key());
            }
        }
        if (chats != chats_) {
            chats_ = std::move(chats);
            emit ChatsChanged();
        }
        if (!chat_.isEmpty() && !rooms_.contains(chat_)) {
            selectChat({});
        } else if (selected != Room()) {
            emit ChatChanged();
        }
        emit ReadyChanged();
        transfers_.Resume();
    }

    auto ClientController::StartStream() -> void {
        listening_ = false;
        emit ReadyChanged();
        gateway_->StartStream([this](std::stop_token stop, StreamEvent event) {
            QMetaObject::invokeMethod(this, [this, stop, event = std::move(event)] {
                if (stop.stop_requested()) {
                    return;
                }
                try {
                    if (const auto *message = std::get_if<wire::ServerEvent>(&event)) {
                        Receive(*message);
                    } else if (const auto *error = std::get_if<std::string>(&event)) {
                        listening_ = false;
                        transfers_.Reset();
                        SetError(QString::fromStdString(*error));
                        emit ReadyChanged();
                    } else {
                        listening_ = true;
                        for (auto it = rooms_.cbegin(); it != rooms_.cend(); ++it) {
                            if (it->is_connected()) {
                                SyncKey(it.key());
                            }
                        }
                    }
                } catch (const std::exception &failure) {
                    SetError(QString::fromUtf8(failure.what()));
                }
            }, Qt::QueuedConnection);
        });
    }

    void ClientController::reconnect() {
        if (gateway_) {
            clearError();
            transfers_.Reset();
            keys_.Reconnect();
            StartStream();
            Refresh();
        }
    }

    auto ClientController::Receive(const wire::ServerEvent &event) -> void {
        if (event.has_contacts_changed()) {
            Refresh();
        } else if (event.has_chat_event()) {
            const auto &entry = event.chat_event();
            const auto chat = QString::fromStdString(entry.chat_id());
            if (entry.type() == wire::ChatLifecycleEvent::PEER_JOINED) {
                SyncKey(chat);
            } else if (entry.type() == wire::ChatLifecycleEvent::PEER_LEFT ||
                       entry.type() == wire::ChatLifecycleEvent::CHAT_CLOSED) {
                Drop(chat);
            }
            Refresh();
        } else if (event.has_dh_key()) {
            const auto chat = QString::fromStdString(event.dh_key().chat_id());
            if (keys_.Receive(chat, event.dh_key().public_key())) {
                SyncKey(chat);
            }
            transfers_.Resume();
            emit ReadyChanged();
        } else if (event.has_cipher_fragment()) {
            transfers_.Receive(event.cipher_fragment());
        }
    }

    auto ClientController::SyncKey(const QString &chat) -> void {
        if (!listening_) {
            return;
        }
        if (const auto key = keys_.Begin(chat)) {
            RunAsync([gateway = gateway_, chat, key = *key] { return gateway->SendPublicKey(chat.toStdString(), key); },
                [this, chat, key = *key](auto result) {
                    if (keys_.Complete(chat, key, result.value_or(false))) {
                        SyncKey(chat);
                    }
                    transfers_.Resume();
                    emit ReadyChanged();
                }, false);
        }
    }

    auto ClientController::Drop(const QString &chat) -> void {
        keys_.Drop(chat);
        transfers_.Drop(chat);
        emit ReadyChanged();
    }

    auto ClientController::Ready() const -> bool {
        const auto room = rooms_.constFind(chat_);
        return listening_ && room != rooms_.cend() && room->is_connected() && keys_.Key(chat_);
    }

    auto ClientController::Resolve(const QString &chat) const -> std::optional<TransferManager::Cipher> {
        const auto room = rooms_.constFind(chat);
        const auto key = keys_.Key(chat);
        if (!listening_ || !key || room == rooms_.cend() || !room->is_connected()) {
            return std::nullopt;
        }
        return TransferManager::Cipher{api::ReadCipherSettings(room->cipher()), key};
    }

    auto ClientController::Room() const -> QVariantMap {
        const auto room = rooms_.constFind(chat_);
        return room == rooms_.cend() ? QVariantMap{} : RoomInfo(*room);
    }

    void ClientController::requestContact(QString target) {
        Act([target](auto &gateway) { gateway.RequestContact(target.trimmed().toStdString()); });
    }

    void ClientController::respond(QString id, bool accept) {
        Act([id, accept](auto &gateway) { gateway.Respond(id.toStdString(), accept); });
    }

    void ClientController::removeContact(QString id) {
        Act([id](auto &gateway) { gateway.RemoveContact(id.toStdString()); });
    }

    void ClientController::createChat(QString peer, int algorithm, int mode, int padding) {
        if (!gateway_) {
            return;
        }
        wire::CreateChatRequest request;
        request.set_peer_user_id(peer.toStdString());
        api::WriteCipherSettings({static_cast<core::CipherAlgorithm>(algorithm), static_cast<core::CipherMode>(mode),
            static_cast<core::PaddingMode>(padding)}, *request.mutable_cipher());
        RunAsync([gateway = gateway_, request] { return gateway->CreateChat(request); }, [this](auto room) {
            if (room) {
                const auto id = QString::fromStdString(room->chat_id());
                if (!rooms_.contains(id)) {
                    chats_.append(RoomInfo(*room));
                    emit ChatsChanged();
                }
                rooms_.insert(id, std::move(*room));
                selectChat(id);
                Refresh();
            }
        });
    }

    void ClientController::selectChat(QString id) {
        if (chat_ == id) {
            return;
        }
        chat_ = std::move(id);
        messages_.removeRows(0, messages_.rowCount());
        if (!chat_.isEmpty()) {
            RunAsync([store = history_.get(), owner = user_, chat = chat_] { return store->List(owner, chat); },
                [this, chat = chat_](auto result) {
                    if (result && chat == chat_) {
                        QList<QStandardItem *> rows;
                        for (auto &row : *result) {
                            rows.append(Item(std::move(row)));
                        }
                        messages_.removeRows(0, messages_.rowCount());
                        messages_.invisibleRootItem()->appendRows(rows);
                    }
                }, false, &history_->Worker());
        }
        emit ChatChanged();
        emit ReadyChanged();
    }

    void ClientController::setConnected(bool connected) {
        if (connected) {
            Act([id = chat_](auto &gateway) { gateway.JoinChat(id.toStdString()); });
        } else {
            Leave(false);
        }
    }

    auto ClientController::Leave(bool both) -> void {
        Act([id = chat_, both](auto &gateway) { gateway.LeaveChat(id.toStdString(), both); }, [this, id = chat_] { Drop(id); });
    }

    void ClientController::disconnectBoth() { Leave(true); }

    void ClientController::closeChat() {
        Act([id = chat_](auto &gateway) { gateway.CloseChat(id.toStdString()); }, [this, id = chat_] { Drop(id); });
    }

    auto ClientController::Send(Message message, QUrl file) -> void {
        if (const auto cipher = Resolve(chat_)) {
            transfers_.Send(gateway_, chat_, *cipher, std::move(message), std::move(file));
        }
    }

    void ClientController::sendText(QString text) {
        if (!text.trimmed().isEmpty()) {
            Send({{}, text.toUtf8(), {}});
        }
    }

    void ClientController::sendFile(QUrl file) {
        if (!file.isEmpty()) {
            Send({}, std::move(file));
        }
    }

    auto ClientController::Save(const QString &chat, const QString &id, bool outgoing, const Message &message) -> void {
        RunAsync([store = history_.get(), owner = user_, chat, id, outgoing, message] {
            return store->Add(owner, chat, id, outgoing, message);
        }, [this, chat](auto row) {
            if (row && !row->isEmpty() && chat == chat_) {
                messages_.appendRow(Item(std::move(*row)));
            }
        }, false, &history_->Worker());
    }

    void ClientController::exportFile(QString id, QUrl path) {
        RunAsync([store = history_.get(), owner = user_, id, path] { store->Export(owner, id, path); },
            [](auto) {}, false, &history_->Worker());
    }
}
