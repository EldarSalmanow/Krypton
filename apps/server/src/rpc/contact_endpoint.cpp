#include <krypton/rpc/contact_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    ContactEndpoint::ContactEndpoint(
        std::shared_ptr<services::ContactService> contacts,
        std::shared_ptr<services::AuthService> auth
    ) : contacts_(std::move(contacts)),
        auth_(std::move(auth)) {}

    auto ContactEndpoint::SendContactRequest(
        grpc::ServerContext *context,
        const api::v1::ContactLoginRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("SendContactRequest", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->Request(auth_context.session.user, request->login());
        });
    }

    auto ContactEndpoint::RespondContactRequest(
        grpc::ServerContext *context,
        const api::v1::RespondRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("RespondContactRequest", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->Respond(auth_context.session.user, request->request_id(), request->accept());
        });
    }

    auto ContactEndpoint::RemoveContact(
        grpc::ServerContext *context,
        const api::v1::ContactIdRequest *request,
        api::v1::Empty *
    ) -> grpc::Status {
        return RunAuthorized("RemoveContact", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->Remove(auth_context.session.user, request->user_id());
        });
    }

    auto ContactEndpoint::GetContactsSnapshot(
        grpc::ServerContext *context,
        const api::v1::Empty *,
        api::v1::ContactsSnapshotResponse *response
    ) -> grpc::Status {
        return RunAuthorized("GetContactsSnapshot", *context, *auth_, [&] (const AuthContext &auth_context) {
            for (const auto &relation : contacts_->List(auth_context.session.user)) {
                if (relation.accepted) {
                    const auto &[id, login] = relation.Peer(auth_context.session.user.id);

                    auto *contact = response->add_contacts();
                    contact->set_user_id(id);
                    contact->set_login(login);
                } else {
                    auto *incoming = response->add_incoming_requests();

                    incoming->set_request_id(relation.request_id);
                    incoming->set_from_login(relation.requester.login);
                }
            }
        });
    }

} // namespace krypton::server::rpc
