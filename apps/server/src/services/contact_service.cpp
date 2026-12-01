#include <krypton/services/contact_service.h>


namespace krypton::server::services {
    using namespace domain;

    namespace {
        auto ValidateTarget(std::string_view target) -> void {
            if (!IsValidLogin(target)) {
                throw Error(ErrorCode::InvalidArgument, "Expected a contact login or UUID");
            }
        }
    } // namespace

    ContactService::ContactService(std::shared_ptr<IContactRepository> contacts, std::shared_ptr<EventHub> events)
        : contacts_(std::move(contacts)), events_(std::move(events)) {}

    auto ContactService::Request(const User &user, const std::string &target) -> void {
        ValidateTarget(target);
        const auto relation = contacts_->Request(user, target);
        events_->Publish(relation.recipient.id, ContactEvent{ContactEvent::Type::RequestReceived, user, relation.request_id});
    }

    auto ContactService::Respond(const User &user, const std::string &request_id, bool accept) -> void {
        RequireUuid(request_id);
        const auto relation = contacts_->Respond(user, request_id, accept);
        const auto type = accept ? ContactEvent::Type::RequestAccepted : ContactEvent::Type::RequestRejected;
        events_->Publish(relation.requester.id, ContactEvent{type, user, relation.request_id});
    }

    auto ContactService::Remove(const User &user, const std::string &target) -> void {
        ValidateTarget(target);
        const auto [relation, rooms] = contacts_->Remove(user, target);
        events_->Publish(relation.Peer(user.id).id, ContactEvent{ContactEvent::Type::ContactRemoved, user, relation.request_id});
        for (const auto &room : rooms) {
            const ChatEvent event{ChatEvent::Type::Closed, room};
            events_->Publish(room.creator.user.id, event);
            events_->Publish(room.peer.user.id, event);
        }
    }

    auto ContactService::List(const User &user) -> std::vector<ContactRelation> {
        return contacts_->ListContacts(user);
    }

} // namespace krypton::server::services
