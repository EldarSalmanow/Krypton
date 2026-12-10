#include <krypton/rpc/contact_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    ContactEndpoint::ContactEndpoint(
        std::shared_ptr<services::ContactService> contacts,
        std::shared_ptr<services::AuthService> auth
    ) : contacts_(std::move(contacts)),
        auth_(std::move(auth)) {}

    auto ContactEndpoint::CreateInvite(
        grpc::ServerContext *context,
        const api::v1::CreateInviteRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("CreateInvite", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->CreateInvite(auth_context.session.user, request->login());
        });
    }

    auto ContactEndpoint::RespondToInvite(
        grpc::ServerContext *context,
        const api::v1::RespondToInviteRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("RespondToInvite", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->RespondToInvite(auth_context.session.user, request->invite_id(), request->accept());
        });
    }

    auto ContactEndpoint::DeleteContact(
        grpc::ServerContext *context,
        const api::v1::DeleteContactRequest *request,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("DeleteContact", *context, *auth_, [&] (const AuthContext &auth_context) {
            contacts_->Delete(auth_context.session.user, request->user_id());
        });
    }

    auto ContactEndpoint::ListContacts(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        api::v1::ListContactsResponse *response
    ) -> grpc::Status {
        return RunAuthorized("ListContacts", *context, *auth_, [&] (const AuthContext &auth_context) {
            for (const auto &relation : contacts_->List(auth_context.session.user)) {
                if (relation.accepted) {
                    const auto &[id, login] = relation.Peer(auth_context.session.user.id);

                    auto *contact = response->add_contacts();
                    contact->set_user_id(id);
                    contact->set_login(login);
                } else {
                    auto *incoming = response->add_invites();

                    incoming->set_id(relation.request_id);
                    incoming->set_from_login(relation.requester.login);
                }
            }
        });
    }

} // namespace krypton::server::rpc
