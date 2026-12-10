#include <krypton/services/contact_service.h>

#include <krypton/api/protocol.h>
#include <krypton/repositories/contact_repository.h>
#include <krypton/server/error.h>


namespace krypton::server::services {

    ContactService::ContactService(
        std::shared_ptr<repositories::ContactRepository> contacts,
        std::shared_ptr<events::EventSubscriptions> events
    ) : contacts_(std::move(contacts)),
        events_(std::move(events)) {}

    auto ContactService::CreateInvite(
        const User &user,
        const std::string &login
    ) -> void {
        if (!api::IsValidLogin(login)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid contact login");
        }

        events_->ContactsChanged(contacts_->Request(user, login));
    }

    auto ContactService::RespondToInvite(
        const User &user,
        const std::string &invite_id,
        bool accept
    ) -> void {
        if (!api::IsValidUUID(invite_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid invite ID");
        }

        events_->ContactsChanged(contacts_->Respond(user, invite_id, accept));
    }

    auto ContactService::Delete(
        const User &user,
        const std::string &peer_id
    ) -> void {
        if (!api::IsValidUUID(peer_id)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid user ID");
        }

        const auto rooms = contacts_->Remove(user, peer_id);

        events_->ContactsChanged(peer_id);

        for (const auto &chat_id : rooms) {
            events_->ChatChanged(peer_id, chat_id, api::v1::ChatEvent::CHAT_DELETED);
        }
    }

    auto ContactService::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        return contacts_->List(user);
    }

} // namespace krypton::server::services
