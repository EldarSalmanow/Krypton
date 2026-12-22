#ifndef KRYPTON_CLIENT_CHAT_VIEW_MODEL_H
#define KRYPTON_CLIENT_CHAT_VIEW_MODEL_H

#include <krypton/client/ui/message_list_model.h>

#include <QUrl>


namespace krypton::client {
    struct ChatSummary;
}


namespace krypton::client::ui {

    class SessionWorker;

    class ChatViewModel : public QObject {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(QVariantList chats READ Chats NOTIFY chatsChanged)
        Q_PROPERTY(QVariantMap selectedChat READ SelectedChat NOTIFY selectedChatChanged)
        Q_PROPERTY(MessageListModel *messages READ Messages CONSTANT)

        Q_PROPERTY(QVariantList algorithms READ Algorithms CONSTANT)
        Q_PROPERTY(QVariantList modes READ Modes CONSTANT)
        Q_PROPERTY(QVariantList paddings READ Paddings CONSTANT)

    public:
        explicit ChatViewModel(
            SessionWorker &worker
        );

    public:
        auto Chats() const -> QVariantList;

        auto SelectedChat() const -> QVariantMap;

        auto Messages() -> MessageListModel *;

        auto Algorithms() const -> QVariantList;

        auto Modes() const -> QVariantList;

        auto Paddings() const -> QVariantList;

    public:
        Q_INVOKABLE void createChat(
            QString user,
            int algorithm,
            int mode,
            int padding
        );

        Q_INVOKABLE void selectChat(
            QString chat
        );

        Q_INVOKABLE void joinChat();

        Q_INVOKABLE void leaveChat(
            bool both
        );

        Q_INVOKABLE void deleteChat();

        Q_INVOKABLE void sendText(
            QString text
        );

        Q_INVOKABLE void sendFile(
            QUrl file
        );

        Q_INVOKABLE void saveAttachment(
            qint64 row,
            QUrl file
        );

    Q_SIGNALS:
        void chatsChanged();

        void selectedChatChanged();

        void chatCreated();

        void textAccepted(
            QString chat,
            QString text
        );

    private:
        auto OnChatsChanged(
            const std::vector<ChatSummary> &chats
        ) -> void;

    private:
        SessionWorker &worker_;
        MessageListModel messages_;
        QVariantList chats_;
        QVariantMap selected_chat_;
        std::string chat_id_;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_CHAT_VIEW_MODEL_H
