#include <krypton/client/services/chat_service.h>

#include <krypton/api/cipher.h>

#include <set>


namespace krypton::client::services {

    ChatService::ChatService(
        network::GrpcClient &grpc,
        TransferService &transfers
    ) : grpc_(grpc),
        transfers_(transfers) {
        connect(&grpc_, &network::GrpcClient::FragmentReceived, this, &ChatService::OnFragmentReceived);
    }

    auto ChatService::CreateChat(
        const std::string &peer_user_id,
        const api::v1::CipherSettings &cipher
    ) -> void {
        if (!api::IsValidCipherSettings(cipher)) {
            Q_EMIT ErrorOccurred(Error{
                .code = ErrorCode::InvalidArgument,
                .message = "Выберите настройки шифрования"
            });

            return;
        }

        const auto create_result = grpc_.CreateChat(peer_user_id, cipher);

        if (!Check(create_result)) {
            return;
        }

        chats_.try_emplace(create_result->id(), *create_result);

        PublishChats();

        Q_EMIT ChatCreated(create_result->id());
    }

    auto ChatService::ListChats() -> bool {
        const auto list_result = grpc_.ListChats();

        if (!Check(list_result)) {
            return false;
        }

        std::set<std::string> active;
        for (const auto &info : *list_result) {
            active.insert(info.id());

            if (const auto [it, inserted] = chats_.try_emplace(info.id(), info); !inserted) {
                auto &chat = it->second;

                if (chat.IsConnected() && !info.connected()) {
                    transfers_.CancelAll(chat.Id());
                }

                chat.Update(info);
            }
        }

        for (auto it = chats_.begin(); it != chats_.end();) {
            if (active.contains(it->first)) {
                ++it;
            } else {
                transfers_.CancelAll(it->first);

                it = chats_.erase(it);
            }
        }

        PublishChats();

        return true;
    }

    auto ChatService::DeleteChat(
        const std::string &chat_id
    ) -> void {
        const auto delete_result = grpc_.DeleteChat(chat_id);

        if (!Check(delete_result)) {
            return;
        }

        transfers_.CancelAll(chat_id);

        chats_.erase(chat_id);

        PublishChats();
    }

    auto ChatService::JoinChat(
        const std::string &chat_id
    ) -> void {
        const auto join_result = grpc_.JoinChat(chat_id);

        if (!Check(join_result)) {
            return;
        }

        if (auto *chat = FindOrLoadChat(chat_id)) {
            chat->Join();

            PublishChats();

            ExchangeKeys(*chat);
        }
    }

    auto ChatService::LeaveChat(
        const std::string &chat_id,
        bool both
    ) -> void {
        const auto leave_result = grpc_.LeaveChat(chat_id, both);

        if (!Check(leave_result)) {
            return;
        }

        if (auto *chat = FindChat(chat_id)) {
            transfers_.CancelAll(chat->Id());

            chat->Leave();

            PublishChats();
        }
    }

    auto ChatService::FindChat(
        const std::string &id
    ) -> Chat * {
        const auto it = chats_.find(id);

        return it == chats_.end() ? nullptr : &it->second;
    }

    auto ChatService::OnConnected() -> void {
        connected_ = true;

        const auto list_result = ListChats();

        if (!list_result) {
            return;
        }

        for (auto &[id, chat] : chats_) {
            ExchangeKeys(chat);
        }
    }

    auto ChatService::OnDisconnected() -> void {
        connected_ = false;

        for (auto &[id, chat] : chats_) {
            chat.ResetKeys();
        }

        PublishChats();
    }

    auto ChatService::OnChatUpdated(
        const api::v1::ChatUpdatedNotification &update
    ) -> void {
        const auto &chat_id = update.chat_id();

        if (update.type() == api::v1::ChatUpdatedNotification::DELETED) {
            transfers_.CancelAll(chat_id);

            chats_.erase(chat_id);

            PublishChats();

            return;
        }

        if (update.type() == api::v1::ChatUpdatedNotification::PEER_LEFT) {
            if (auto *chat = FindChat(chat_id)) {
                transfers_.CancelAll(chat_id);

                chat->ResetKeys();

                PublishChats();
            }
        }

        if (ListChats() && update.type() == api::v1::ChatUpdatedNotification::PEER_JOINED) {
            if (auto *chat = FindChat(chat_id)) {
                ExchangeKeys(*chat);
            }
        }
    }

    auto ChatService::OnPublicKeyReceived(
        const api::v1::DhPublicKeyNotification &key
    ) -> void {
        if (auto *chat = FindOrLoadChat(key.chat_id())) {
            ExchangeKeys(*chat, &key.public_key());
        }
    }

    template<typename T>
    auto ChatService::Check(
        const Result<T> &result
    ) -> bool {
        if (!result) {
            Q_EMIT ErrorOccurred(result.error());
        }

        return result.has_value();
    }

    auto ChatService::FindOrLoadChat(
        const std::string &id
    ) -> Chat * {
        if (auto *chat = FindChat(id)) {
            return chat;
        }

        return ListChats() ? FindChat(id) : nullptr;
    }

    auto ChatService::PublishChats() -> void {
        std::vector<ChatSummary> rows;

        for (const auto &[id, chat] : chats_) {
            rows.push_back(chat.Summary());
        }

        Q_EMIT ChatsChanged(std::move(rows));
    }

    auto ChatService::ExchangeKeys(
        Chat &chat,
        const std::string *peer_key
    ) -> void {
        if (!connected_ || !chat.IsConnected()) {
            return;
        }

        auto exchange = chat.Exchange();

        if (!Check(exchange)) {
            return;
        }

        auto *keys = *exchange;

        if (peer_key) {
            auto update = keys->AcceptPublicKey(*peer_key);

            if (!Check(update) || (*update == KeyUpdate::Unchanged && chat.Key())) {
                return;
            }

            if (*update == KeyUpdate::Replaced) {
                transfers_.CancelAll(chat.Id());

                PublishChats();
            }
        }

        if (!keys->IsPublicKeySent()) {
            const auto send_result = grpc_.SendPublicKey(chat.Id(), keys->PublicKey());

            if (!send_result) {
                if (send_result.error().code == ErrorCode::NotFound) {
                    transfers_.CancelAll(chat.Id());

                    chat.Leave();

                    PublishChats();
                } else if (send_result.error().code != ErrorCode::NotReady) {
                    Q_EMIT ErrorOccurred(send_result.error());
                }

                return;
            }

            keys->MarkPublicKeySent();
        }

        if (chat.IsReady()) {
            transfers_.Receiver().OnChatReady(chat);

            PublishChats();
        }
    }

    auto ChatService::OnFragmentReceived(
        const api::v1::Fragment &fragment
    ) -> void {
        const bool first = fragment.index() == 0 && fragment.type() != api::v1::ABORT;

        const auto *chat = first ? FindOrLoadChat(fragment.chat_id()) : FindChat(fragment.chat_id());

        if (chat && chat->IsConnected()) {
            Check(transfers_.Receiver().ReceiveFragment(*chat, fragment));
        }
    }

} // namespace krypton::client::services
