#include <krypton/services/contact_service.h>
#include <krypton/repositories/contact_repository.h>
#include <krypton/server/validation.h>


namespace krypton::server::services {

    namespace {
        auto ValidateTarget(
            std::string_view target
        ) -> void {
            if (!IsValidLogin(target)) {
                throw Error(ErrorCode::InvalidArgument, "Expected a contact login or UUID");
            }
        }
    } // namespace

    ContactService::ContactService(
        std::shared_ptr<repositories::ContactRepository> contacts,
        std::shared_ptr<events::EventSubscriptions> events
    ) : contacts_(std::move(contacts)), events_(std::move(events)) {}

    auto ContactService::Request(
        const User &user,
        const std::string &target
    ) -> void {
        ValidateTarget(target);
        const auto relation = contacts_->Request(user, target);
        events_->Send(relation.recipient.id, events::ContactEvent{
            events::ContactEvent::Type::RequestReceived, user, relation.request_id
        });
    }

    auto ContactService::Respond(
        const User &user,
        const std::string &request_id,
        bool accept
    ) -> void {
        RequireUuid(request_id);
        const auto relation = contacts_->Respond(user, request_id, accept);
        const auto type = accept ? events::ContactEvent::Type::RequestAccepted : events::ContactEvent::Type::RequestRejected;
        events_->Send(relation.requester.id, events::ContactEvent{type, user, relation.request_id});
    }

    auto ContactService::Remove(
        const User &user,
        const std::string &target
    ) -> void {
        ValidateTarget(target);
        const auto [relation, rooms] = contacts_->Remove(user, target);

        events_->Send(relation.Peer(user.id).id, events::ContactEvent{
            events::ContactEvent::Type::ContactRemoved, user, relation.request_id
        });
        for (const auto &room : rooms) {
            const events::ChatEvent event{events::ChatEvent::Type::Closed, room};
            events_->Send(room.creator.user.id, event);
            events_->Send(room.peer.user.id, event);
        }
    }

    auto ContactService::List(
        const User &user
    ) -> std::vector<ContactRelation> {
        return contacts_->List(user);
    }

} // namespace krypton::server::services
