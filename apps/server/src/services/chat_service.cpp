#include <krypton/services/chat_service.h>

#include <krypton/api/cipher.h>
#include <krypton/api/validation.h>

#include <krypton/repositories/chat_repository.h>
#include <krypton/server/error.h>


namespace krypton::server::services {

    ChatService::ChatService(
        std::shared_ptr<repositories::ChatRepository> chats,
        std::shared_ptr<NotificationService> notifications
    ) : chats_(std::move(chats)),
        notifications_(std::move(notifications)) {}

    auto ChatService::Create(
        const User &user,
        const std::string &peer_id,
        const api::v1::CipherSettings &cipher
    ) -> ChatRoom {
        if (!api::IsValidUUID(peer_id) || !api::IsValidCipherSettings(cipher)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid peer ID or cipher settings");
        }

        auto room = chats_->Create(user, peer_id, cipher);

        notifications_->NotifyChatEvent(peer_id, room.id, api::v1::ChatUpdatedNotification::CREATED);

        return room;
    }

    auto ChatService::Delete(
        const User &user,
        const std::string &chat_id
    ) -> void {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        if (const auto peer_id = chats_->Close(user, chat_id)) {
            notifications_->NotifyChatEvent(*peer_id, chat_id, api::v1::ChatUpdatedNotification::DELETED);
        }
    }

    auto ChatService::SetConnected(
        const Session &session,
        const std::string &chat_id,
        PresenceChange change
    ) -> void {
        if (!api::IsValidUUID(chat_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid chat ID");
        }

        const auto room = chats_->SetConnected(session, chat_id, change);

        if (!room) {
            return;
        }

        const auto &peer = room->Other(session.user.id);

        if (change != PresenceChange::Join) {
            notifications_->NotifyChatEvent(peer.user.id, chat_id, api::v1::ChatUpdatedNotification::PEER_LEFT);
        } else if (!peer.connection_id.empty()) {
            notifications_->NotifyChatEvent(peer.user.id, chat_id, api::v1::ChatUpdatedNotification::PEER_JOINED);
        }
    }

    auto ChatService::List(
        const User &user
    ) -> std::vector<ChatRoom> {
        return chats_->List(user);
    }

    auto ChatService::SendPublicKey(
        const User &user,
        const std::string &chat_id,
        const std::string &public_key
    ) -> void {
        if (public_key.size() != api::CHAT_DH_PUBLIC_KEY_BYTES) {
            throw Error(ErrorCode::InvalidArgument, "Invalid Diffie-Hellman public key size");
        }

        const auto room = chats_->RequireConnected(user, chat_id);

        notifications_->NotifyPublicKey(room, user.id, public_key);
    }

} // namespace krypton::server::services
