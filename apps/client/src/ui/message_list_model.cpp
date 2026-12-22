#include <krypton/client/ui/message_list_model.h>


namespace krypton::client::ui {

    MessageListModel::Row::Row(
        const repositories::MessageRecord &message
    ) : id(message.row_id),
        outgoing(message.outgoing),
        file_name(QString::fromStdString(message.file_name)),
        text(QString::fromStdString(message.text)),
        time(QString::fromStdString(message.created_at).mid(11, 5)) {
        if (!message.preview.empty()) {
            const auto bytes = QByteArray::fromRawData(
                reinterpret_cast<const char *>(message.preview.data()), message.preview.size()
            );
            preview = QString::fromLatin1("data:image/png;base64," + bytes.toBase64());
        }
    }

    auto MessageListModel::rowCount(
        const QModelIndex &parent
    ) const -> int {
        return parent.isValid() ? 0 : static_cast<int>(rows_.size());
    }

    auto MessageListModel::roleNames() const -> QHash<int, QByteArray> {
        return {
            {RowIdRole, "rowId"}, {OutgoingRole, "outgoing"}, {FileNameRole, "fileName"},
            {TextRole, "text"}, {PreviewRole, "preview"}, {TimeRole, "time"}
        };
    }

    auto MessageListModel::data(
        const QModelIndex &index,
        int role
    ) const -> QVariant {
        if (!index.isValid() || index.row() >= rowCount() || index.column() != 0) {
            return {};
        }

        const auto &row = rows_[index.row()];

        switch (role) {
            case RowIdRole: return row.id;
            case OutgoingRole: return row.outgoing;
            case FileNameRole: return row.file_name;
            case TextRole: return row.text;
            case PreviewRole: return row.preview;
            case TimeRole: return row.time;
            default: return {};
        }
    }

    auto MessageListModel::HasMore() const -> bool {
        return has_more_;
    }

    auto MessageListModel::Loading() const -> bool {
        return loading_;
    }

    auto MessageListModel::SetChat(
        const std::string &chat_id
    ) -> void {
        if (chat_id_ == chat_id) {
            return;
        }

        beginResetModel();
        chat_id_ = chat_id;
        rows_.clear();
        ++request_;
        has_more_ = false;
        loading_ = !chat_id_.empty();
        endResetModel();
        Q_EMIT historyChanged();

        if (loading_) {
            Q_EMIT MessagesRequested(chat_id_, 0, request_);
        }
    }

    void MessageListModel::loadMore() {
        if (loading_ || !has_more_ || rows_.empty()) {
            return;
        }

        loading_ = true;
        Q_EMIT historyChanged();
        Q_EMIT MessagesRequested(chat_id_, rows_.front().id, ++request_);
    }

    auto MessageListModel::OnMessagesLoaded(
        std::uint64_t request,
        std::int64_t before,
        const repositories::MessagePage &page
    ) -> void {
        if (request != request_ || !loading_) {
            return;
        }

        if (!before) {
            beginResetModel();
            rows_.clear();

            for (const auto &message : page.messages) {
                rows_.emplace_back(message);
            }

            endResetModel();
        } else if (!page.messages.empty()) {
            beginInsertRows({}, 0, static_cast<int>(page.messages.size()) - 1);

            for (auto it = page.messages.rbegin(); it != page.messages.rend(); ++it) {
                rows_.emplace_front(*it);
            }

            endInsertRows();
        }

        has_more_ = page.has_more;
        loading_ = false;
        Q_EMIT historyChanged();

        if (!before) {
            Q_EMIT scrollToEnd();
        }
    }

    auto MessageListModel::OnMessagesLoadFailed(
        std::uint64_t request
    ) -> void {
        if (request == request_) {
            loading_ = false;
            Q_EMIT historyChanged();
        }
    }

    auto MessageListModel::OnMessageSaved(
        const std::string &chat_id,
        const repositories::MessageRecord &message
    ) -> void {
        if (chat_id != chat_id_) {
            return;
        }

        beginInsertRows({}, rowCount(), rowCount());
        rows_.emplace_back(message);
        endInsertRows();
        Q_EMIT scrollToEnd();
    }

} // namespace krypton::client::ui
