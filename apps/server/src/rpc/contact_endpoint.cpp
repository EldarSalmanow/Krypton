#include <krypton/rpc/contact_endpoint.h>

#include "request.h"


namespace krypton::server::rpc {
    namespace wire = api::v1;

    ContactEndpoint::ContactEndpoint(
        std::shared_ptr<services::ContactService> contacts,
        std::shared_ptr<services::AuthService> auth
    ) : contacts_(std::move(contacts)), auth_(std::move(auth)) {}

    auto ContactEndpoint::SendContactRequest(
        grpc::ServerContext *context,
        const wire::ContactTargetRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        contacts_->Request(RequireSession(*context, *auth_).user, request->target_login_or_id());
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("SendContactRequest", error);
    }

    auto ContactEndpoint::RespondContactRequest(
        grpc::ServerContext *context,
        const wire::RespondRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        contacts_->Respond(RequireSession(*context, *auth_).user, request->request_id(), request->accept());
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("RespondContactRequest", error);
    }

    auto ContactEndpoint::RemoveContact(
        grpc::ServerContext *context,
        const wire::ContactTargetRequest *request,
        wire::Empty *
    ) -> grpc::Status try {
        contacts_->Remove(RequireSession(*context, *auth_).user, request->target_login_or_id());
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("RemoveContact", error);
    }

    auto ContactEndpoint::GetContactsSnapshot(
        grpc::ServerContext *context,
        const wire::Empty *,
        wire::ContactsSnapshotResponse *response
    ) -> grpc::Status try {
        const auto session = RequireSession(*context, *auth_);
        for (const auto &relation : contacts_->List(session.user)) {
            if (relation.accepted) {
                const auto &peer = relation.Peer(session.user.id);
                auto *contact = response->add_contacts();
                contact->set_user_id(peer.id);
                contact->set_login(peer.login);
            } else if (relation.recipient.id == session.user.id) {
                auto *incoming = response->add_incoming_requests();
                incoming->set_request_id(relation.request_id);
                incoming->set_from_user_id(relation.requester.id);
                incoming->set_from_login(relation.requester.login);
            }
        }
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("GetContactsSnapshot", error);
    }

} // namespace krypton::server::rpc
