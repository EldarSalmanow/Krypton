#include <krypton/client/ui/chat_view_model.h>

#include <krypton/api/cipher.h>

#include <krypton/client/services/session_service.h>
#include <krypton/client/ui/session_worker.h>

#include <QFileInfo>


namespace krypton::client::ui {

    namespace {

        template<typename Enum>
        auto Options(
            Enum last
        ) -> QVariantList {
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

    ChatViewModel::ChatViewModel(
        SessionWorker &worker
    ) : worker_(worker) {
        const auto *session = worker.Session();

        connect(session, &services::SessionService::ChatsChanged, this, &ChatViewModel::OnChatsChanged);
        connect(session, &services::SessionService::ChatCreated, this, [this] (const std::string &id) {
            selectChat(QString::fromStdString(id));

            Q_EMIT chatCreated();
        });

        connect(session, &services::SessionService::TextAccepted, this, [this] (const std::string &id, const std::string &text) {
            Q_EMIT textAccepted(QString::fromStdString(id), QString::fromStdString(text));
        });

        connect(&messages_, &MessageListModel::MessagesRequested, session, &services::SessionService::LoadMessages);
        connect(session, &services::SessionService::MessagesLoaded, &messages_, &MessageListModel::OnMessagesLoaded);
        connect(session, &services::SessionService::MessagesLoadFailed, &messages_, &MessageListModel::OnMessagesLoadFailed);
        connect(session, &services::SessionService::MessageSaved, &messages_, &MessageListModel::OnMessageSaved);
    }

    auto ChatViewModel::Chats() const -> QVariantList {
        return chats_;
    }

    auto ChatViewModel::SelectedChat() const -> QVariantMap {
        return selected_chat_;
    }

    auto ChatViewModel::Messages() -> MessageListModel * {
        return &messages_;
    }

    auto ChatViewModel::Algorithms() const -> QVariantList {
        return Options(api::v1::CipherAlgorithm_MAX);
    }

    auto ChatViewModel::Modes() const -> QVariantList {
        return Options(api::v1::CipherMode_MAX);
    }

    auto ChatViewModel::Paddings() const -> QVariantList {
        return Options(api::v1::PaddingMode_MAX);
    }

    auto ChatViewModel::OnChatsChanged(
        const std::vector<ChatSummary> &chats
    ) -> void {
        chats_.clear();

        for (const auto &[info, ready] : chats) {
            chats_.append(QVariantMap{
                {"id", QString::fromStdString(info.id())},
                {"peer", QString::fromStdString(info.peer_login())},
                {"cipher", QString::fromStdString(api::FormatCipherSummary(info.cipher()))},
                {"connected", info.connected()},
                {"ready", ready}
            });
        }

        Q_EMIT chatsChanged();

        selectChat(QString::fromStdString(chat_id_));
    }

    void ChatViewModel::selectChat(
        QString chat
    ) {
        QVariantMap selected;

        for (const auto &item : chats_) {
            if (item.toMap().value("id") == chat) {
                selected = item.toMap();

                break;
            }
        }

        if (selected_chat_ == selected) {
            return;
        }

        selected_chat_ = std::move(selected);
        chat_id_ = selected_chat_.isEmpty() ? std::string{} : chat.toStdString();
        messages_.SetChat(chat_id_);

        Q_EMIT selectedChatChanged();
    }

    void ChatViewModel::createChat(
        QString user,
        int algorithm,
        int mode,
        int padding
    ) {
        api::v1::CipherSettings cipher;
        cipher.set_algorithm(static_cast<api::v1::CipherAlgorithm>(algorithm));
        cipher.set_mode(static_cast<api::v1::CipherMode>(mode));
        cipher.set_padding(static_cast<api::v1::PaddingMode>(padding));

        worker_.Execute([user, cipher] (services::SessionService &session) {
            if (auto *chats = session.Chats()) {
                chats->CreateChat(user.toStdString(), cipher);
            }
        });
    }

    void ChatViewModel::joinChat() {
        worker_.Execute([id = chat_id_] (services::SessionService &session) {
            if (auto *chats = session.Chats()) {
                chats->JoinChat(id);
            }
        });
    }

    void ChatViewModel::leaveChat(
        bool both
    ) {
        worker_.Execute([id = chat_id_, both] (services::SessionService &session) {
            if (auto *chats = session.Chats()) {
                chats->LeaveChat(id, both);
            }
        });
    }

    void ChatViewModel::deleteChat() {
        worker_.Execute([id = chat_id_] (services::SessionService &session) {
            if (auto *chats = session.Chats()) {
                chats->DeleteChat(id);
            }
        });
    }

    void ChatViewModel::sendText(
        QString text
    ) {
        if (!text.trimmed().isEmpty()) {
            worker_.Execute([id = chat_id_, text] (services::SessionService &session) {
                session.SendText(id, text.toStdString());
            });
        }
    }

    void ChatViewModel::sendFile(
        QUrl file
    ) {
        if (file.isLocalFile()) {
            const auto path = QFileInfo(file.toLocalFile()).filesystemFilePath();

            worker_.Execute([id = chat_id_, path] (services::SessionService &session) {
                session.SendFile(id, path);
            });
        }
    }

    void ChatViewModel::saveAttachment(
        qint64 row,
        QUrl file
    ) {
        if (file.isLocalFile()) {
            const auto path = QFileInfo(file.toLocalFile()).filesystemFilePath();

            worker_.Execute([id = chat_id_, row, path] (services::SessionService &session) {
                session.SaveAttachment(id, row, path);
            });
        }
    }

} // namespace krypton::client::ui
