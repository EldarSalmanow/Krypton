#ifndef KRYPTON_CLIENT_MESSAGE_LIST_MODEL_H
#define KRYPTON_CLIENT_MESSAGE_LIST_MODEL_H

#include <krypton/client/repositories/message_repository.h>

#include <QAbstractListModel>
#include <QtQml/qqmlregistration.h>

#include <deque>


namespace krypton::client::ui {

    class MessageListModel : public QAbstractListModel {
        Q_OBJECT
        QML_ELEMENT
        QML_UNCREATABLE("Created by the application")

        Q_PROPERTY(bool hasMore READ HasMore NOTIFY historyChanged)
        Q_PROPERTY(bool loading READ Loading NOTIFY historyChanged)

    public:
        enum Role {
            RowIdRole = Qt::UserRole + 1,
            OutgoingRole,
            FileNameRole,
            TextRole,
            PreviewRole,
            TimeRole
        };

        auto rowCount(
            const QModelIndex &parent = {}
        ) const -> int override;

        auto data(
            const QModelIndex &index,
            int role
        ) const -> QVariant override;

        auto roleNames() const -> QHash<int, QByteArray> override;

    public:
        auto HasMore() const -> bool;

        auto Loading() const -> bool;

        auto SetChat(
            const std::string &chat_id
        ) -> void;

        Q_INVOKABLE void loadMore();

        auto OnMessagesLoaded(
            std::uint64_t request,
            std::int64_t before,
            const repositories::MessagePage &page
        ) -> void;

        auto OnMessagesLoadFailed(
            std::uint64_t request
        ) -> void;

        auto OnMessageSaved(
            const std::string &chat_id,
            const repositories::MessageRecord &message
        ) -> void;

    Q_SIGNALS:
        void historyChanged();

        void scrollToEnd();

        void MessagesRequested(
            std::string chat_id,
            std::int64_t before,
            std::uint64_t request
        );

    private:
        struct Row {
            explicit Row(
                const repositories::MessageRecord &message
            );

            qint64 id;
            bool outgoing;
            QString file_name;
            QString text;
            QString preview;
            QString time;
        };

        std::deque<Row> rows_;
        std::string chat_id_;
        std::uint64_t request_ = 0;
        bool loading_ = false;
        bool has_more_ = false;
    };

} // namespace krypton::client::ui

#endif //KRYPTON_CLIENT_MESSAGE_LIST_MODEL_H
