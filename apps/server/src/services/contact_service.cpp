#include <krypton/services/contact_service.h>

#include <krypton/api/validation.h>

#include <krypton/repositories/contact_repository.h>
#include <krypton/server/error.h>


namespace krypton::server::services {

    ContactService::ContactService(
        std::shared_ptr<repositories::ContactRepository> contacts,
        std::shared_ptr<NotificationService> notifications
    ) : contacts_(std::move(contacts)),
        notifications_(std::move(notifications)) {}

    auto ContactService::CreateInvite(
        const User &user,
        const std::string &login
    ) -> void {
        if (!api::IsValidLogin(login)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid contact login");
        }

        notifications_->NotifyContactsChanged(contacts_->Request(user, login));
    }

    auto ContactService::RespondToInvite(
        const User &user,
        const std::string &invite_id,
        bool accept
    ) -> void {
        if (!api::IsValidUUID(invite_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid invite ID");
        }

        notifications_->NotifyContactsChanged(contacts_->Respond(user, invite_id, accept));
    }

    auto ContactService::Delete(
        const User &user,
        const std::string &peer_id
    ) -> void {
        if (!api::IsValidUUID(peer_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid user ID");
        }

        const auto closed_chats = contacts_->Remove(user, peer_id);

        notifications_->NotifyContactsChanged(peer_id);

        for (const auto &chat_id : closed_chats) {
            notifications_->NotifyChatEvent(peer_id, chat_id, api::v1::ChatUpdatedNotification::DELETED);
        }
    }

    auto ContactService::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        return contacts_->List(user);
    }

} // namespace krypton::server::services
