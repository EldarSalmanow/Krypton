#ifndef KRYPTON_SERVER_CONTACT_ENDPOINT_H
#define KRYPTON_SERVER_CONTACT_ENDPOINT_H

#include <krypton/services/contact_service.h>

#include "contacts.grpc.pb.h"


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    class ContactEndpoint : public api::v1::ContactService::Service {
    public:
        ContactEndpoint(
            std::shared_ptr<services::ContactService> contacts,
            std::shared_ptr<services::AuthService> auth
        );

    public:
        auto SendContactRequest(
            grpc::ServerContext *,
            const api::v1::ContactLoginRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto RespondContactRequest(
            grpc::ServerContext *,
            const api::v1::RespondRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto RemoveContact(
            grpc::ServerContext *,
            const api::v1::ContactIdRequest *,
            api::v1::Empty *
        ) -> grpc::Status override;

        auto GetContactsSnapshot(
            grpc::ServerContext *,
            const api::v1::Empty *,
            api::v1::ContactsSnapshotResponse *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::ContactService> contacts_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_CONTACT_ENDPOINT_H
