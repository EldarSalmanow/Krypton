#include <krypton/services/contact_service.h>
#include <krypton/repositories/contact_repository.h>
#include <krypton/server/validation.h>


namespace krypton::server::services {

    ContactService::ContactService(
        std::shared_ptr<repositories::ContactRepository> contacts,
        std::shared_ptr<events::EventSubscriptions> events
    ) : contacts_(std::move(contacts)),
        events_(std::move(events)) {}

    auto ContactService::Request(
        const User &user,
        const std::string &login
    ) -> void {
        if (!IsValidLogin(login)) {
            throw Error(ErrorCode::InvalidArgument, "Invalid contact login");
        }

        events_->ContactsChanged(contacts_->Request(user, login));
    }

    auto ContactService::Respond(
        const User &user,
        const std::string &request_id,
        bool accept
    ) -> void {
        RequireUuid(request_id);

        events_->ContactsChanged(contacts_->Respond(user, request_id, accept));
    }

    auto ContactService::Remove(
        const User &user,
        const std::string &peer_id
    ) -> void {
        RequireUuid(peer_id);

        const auto rooms = contacts_->Remove(user, peer_id);

        events_->ContactsChanged(peer_id);

        for (const auto &room : rooms) {
            events_->ChatChanged(peer_id, room.id, api::v1::ChatLifecycleEvent::CHAT_CLOSED);
        }
    }

    auto ContactService::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        return contacts_->List(user);
    }

} // namespace krypton::server::services
