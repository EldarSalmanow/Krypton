#include <krypton/client/session.h>

#include <krypton/api/cipher.h>
#include <krypton/api/validation.h>

#include <set>


namespace krypton::client {

    Session::Session(
        const QString &history_directory
    ) : history_(history_directory),
        transfers_(this) {
        connect(&transfers_, &Transfers::Failed, this, &Session::Failed);
        connect(&transfers_, &Transfers::ProgressChanged, this, &Session::ProgressChanged);
        connect(&transfers_, &Transfers::Completed, this,
                [this] (QString chat, QString id, bool outgoing, const Message &message) {
            Execute([&] {
                const auto row = history_.Save(chat, id, outgoing, message);
                if (!row.isEmpty()) {
                    Q_EMIT MessageSaved(chat, row);
                }
            });
        });
    }

    Session::~Session() {
        Logout();
    }

    auto Session::Execute(const std::function<void()> &command) -> void {
        try {
            command();
        } catch (const std::exception &error) {
            Q_EMIT Failed(QString::fromUtf8(error.what()));
        }
    }

    auto Session::Authenticate(
        QString address,
        QString login,
        QString password,
        bool registration
    ) -> void {
        const auto name = login.trimmed().toStdString();
        const auto secret = password.toStdString();
        address = address.trimmed();

        if (address.isEmpty() || !api::IsValidLogin(name) || !api::IsValidPassword(secret)) {
            throw std::invalid_argument("Проверьте адрес, логин и пароль");
        }

        auto gateway = std::make_unique<Gateway>(address.toStdString());
        const auto account = registration ? gateway->Register(name, secret) : gateway->Login(name, secret);
        history_.Open(address + '\n' + QString::fromStdString(account.user_id()));
        gateway_ = std::move(gateway);

        connect(gateway_.get(), &Gateway::Ready, this, &Session::OnReady);
        connect(gateway_.get(), &Gateway::Disconnected, this, [this] (const QString &reason) {
            Disconnect();
            Q_EMIT Failed(reason);
        });
        connect(gateway_.get(), &Gateway::NotificationReceived, this, [this] (const auto &event) {
            Execute([&] { HandleNotification(event); });
        });
        connect(gateway_.get(), &Gateway::FragmentReceived, this, [this] (const auto &fragment) {
            Execute([&] {
                auto *chat = FindChat(fragment.chat_id());
                if (chat && chat->info.connected()) {
                    transfers_.Receive(*chat, fragment);
                }
            });
        });

        Q_EMIT AccountChanged(QString::fromStdString(account.login()));
        gateway_->StartListening();
    }

    auto Session::OnReady() -> void {
        online_ = true;
        Q_EMIT OnlineChanged(true);

        Execute([this] { LoadContacts(); });
        Execute([this] { LoadChats(); });
        for (auto &[id, chat] : chats_) {
            Execute([&] { ExchangeKeys(chat); });
        }
    }

    auto Session::Disconnect() -> void {
        gateway_->StopListening();
        transfers_.Clear();
        for (auto &[id, chat] : chats_) {
            chat.exchange.reset();
        }

        online_ = false;
        Q_EMIT OnlineChanged(false);
        PublishChats();
    }

    auto Session::Logout() -> void {
        if (!gateway_) {
            return;
        }

        Disconnect();
        Execute([this] { gateway_->Logout(); });
        gateway_.reset();
        history_.Close();
        chats_.clear();

        Q_EMIT ContactsChanged({}, {});
        Q_EMIT ChatsChanged({});
        Q_EMIT AccountChanged({});
    }

    auto Session::Reconnect() -> void {
        if (gateway_ && !online_) {
            gateway_->StartListening();
        }
    }

    auto Session::LoadContacts() -> void {
        const auto response = gateway_->ListContacts();
        QVariantList contacts;
        QVariantList invites;

        for (const auto &contact : response.contacts()) {
            contacts.append(QVariantMap{
                {"id", QString::fromStdString(contact.user_id())},
                {"login", QString::fromStdString(contact.login())}
            });
        }
        for (const auto &invite : response.invites()) {
            invites.append(QVariantMap{
                {"id", QString::fromStdString(invite.id())},
                {"login", QString::fromStdString(invite.from_login())}
            });
        }

        Q_EMIT ContactsChanged(contacts, invites);
    }

    auto Session::Invite(QString login) -> void {
        const auto name = login.trimmed().toStdString();
        if (!api::IsValidLogin(name)) {
            throw std::invalid_argument("Некорректный логин");
        }

        gateway_->CreateInvite(name);
        LoadContacts();
    }

    auto Session::Respond(QString id, bool accept) -> void {
        gateway_->RespondToInvite(id.toStdString(), accept);
        LoadContacts();
    }

    auto Session::DeleteContact(QString user) -> void {
        gateway_->DeleteContact(user.toStdString());
        LoadContacts();
        LoadChats();
    }

    auto Session::FindChat(const std::string &id) -> Chat * {
        if (!chats_.contains(id)) {
            LoadChats();
        }
        const auto it = chats_.find(id);
        return it == chats_.end() ? nullptr : &it->second;
    }

    auto Session::LoadChats() -> void {
        const auto response = gateway_->ListChats();
        std::set<std::string> active;

        for (const auto &info : response.chats()) {
            active.insert(info.id());
            auto &chat = chats_[info.id()];
            if (chat.info.connected() && !info.connected()) {
                ResetChat(chat);
            }
            chat.info = info;
        }

        for (auto it = chats_.begin(); it != chats_.end();) {
            if (active.contains(it->first)) {
                ++it;
            } else {
                ResetChat(it->second);
                it = chats_.erase(it);
            }
        }
        PublishChats();
    }

    auto Session::PublishChats() -> void {
        QVariantList rows;
        for (const auto &[id, chat] : chats_) {
            rows.append(QVariantMap{
                {"id", QString::fromStdString(id)},
                {"peer", QString::fromStdString(chat.info.peer_login())},
                {"cipher", QString::fromStdString(api::FormatCipherSummary(chat.info.cipher()))},
                {"connected", chat.info.connected()},
                {"ready", online_ && chat.info.connected() && chat.Key() != nullptr}
            });
        }
        Q_EMIT ChatsChanged(rows);
    }

    auto Session::CreateChat(QString user, int algorithm, int mode, int padding) -> void {
        wire::CipherSettings settings;
        settings.set_algorithm(static_cast<wire::CipherAlgorithm>(algorithm));
        settings.set_mode(static_cast<wire::CipherMode>(mode));
        settings.set_padding(static_cast<wire::PaddingMode>(padding));
        if (!api::IsValidCipherSettings(settings)) {
            throw std::invalid_argument("Выберите настройки шифрования");
        }

        const auto chat = gateway_->CreateChat(user.toStdString(), settings);
        LoadChats();
        Q_EMIT ChatCreated(QString::fromStdString(chat.id()));
    }

    auto Session::JoinChat(QString chat) -> void {
        const auto id = chat.toStdString();
        gateway_->JoinChat(id);
        LoadChats();
        ExchangeKeys(chats_.at(id));
    }

    auto Session::LeaveChat(QString chat, bool both) -> void {
        const auto id = chat.toStdString();
        gateway_->LeaveChat(id, both);
        ResetChat(chats_.at(id));
        LoadChats();
    }

    auto Session::DeleteChat(QString chat) -> void {
        const auto id = chat.toStdString();
        gateway_->DeleteChat(id);
        ResetChat(chats_.at(id));
        chats_.erase(id);
        PublishChats();
    }

    auto Session::ResetChat(Chat &chat) -> void {
        transfers_.Forget(chat.info.id());
        chat.exchange.reset();
    }

    auto Session::ExchangeKeys(Chat &chat) -> void {
        if (!online_ || !chat.info.connected()) {
            return;
        }
        if (!chat.exchange) {
            chat.exchange.emplace();
        }

        auto &exchange = *chat.exchange;
        if (!exchange.sent) {
            exchange.sent = gateway_->SendPublicKey(chat.info.id(), exchange.PublicKey());
        }
        if (chat.Key()) {
            transfers_.ProvideKey(chat);
            PublishChats();
        }
    }

    auto Session::HandleNotification(const wire::Notification &notification) -> void {
        using Event = wire::ChatUpdatedNotification;

        switch (notification.event_case()) {
            case wire::Notification::kContactsUpdated:
                LoadContacts();
                break;

            case wire::Notification::kChatUpdated: {
                const auto &event = notification.chat_updated();
                const auto &id = event.chat_id();

                if ((event.type() == Event::PEER_LEFT || event.type() == Event::DELETED) && chats_.contains(id)) {
                    ResetChat(chats_.at(id));
                }
                LoadChats();
                if (event.type() == Event::PEER_JOINED && chats_.contains(id)) {
                    ExchangeKeys(chats_.at(id));
                }
                break;
            }

            case wire::Notification::kDhPublicKey: {
                const auto &key = notification.dh_public_key();
                auto *chat = FindChat(key.chat_id());
                if (!chat || !chat->info.connected()) {
                    return;
                }
                if (!chat->exchange) {
                    chat->exchange.emplace();
                }
                auto &exchange = *chat->exchange;
                const bool had_key = exchange.Key() != nullptr;
                if (exchange.Accept(key.public_key()) && had_key) {
                    transfers_.Forget(key.chat_id());
                    exchange.sent = false;
                }
                ExchangeKeys(*chat);
                break;
            }

            default:
                break;
        }
    }

    auto Session::LoadMessages(QString chat, qint64 before) -> void {
        History::Page page;
        Execute([&] { page = history_.Load(chat, before); });
        Q_EMIT MessagesLoaded(chat, before, page.rows, page.has_more);
    }

    auto Session::Send(QString chat, Message message, QUrl file) -> void {
        const auto &room = chats_.at(chat.toStdString());
        if (!online_ || !room.info.connected() || !room.Key()) {
            throw std::runtime_error("Сеансовый ключ ещё не согласован");
        }
        transfers_.Send(*gateway_, room, std::move(message), file);
    }

    auto Session::ExportFile(QString chat, qint64 row, QUrl file) -> void {
        history_.Export(chat, row, file);
    }

    auto Session::Cancel(QString tag) -> void {
        transfers_.Cancel(tag);
    }

} // namespace krypton::client
