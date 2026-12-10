#ifndef KRYPTON_SERVER_CONTACT_ENDPOINT_H
#define KRYPTON_SERVER_CONTACT_ENDPOINT_H

#include <krypton/services/contact_service.h>

#include <contacts.grpc.pb.h>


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
        auto CreateInvite(
            grpc::ServerContext *,
            const api::v1::CreateInviteRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto RespondToInvite(
            grpc::ServerContext *,
            const api::v1::RespondToInviteRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto DeleteContact(
            grpc::ServerContext *,
            const api::v1::DeleteContactRequest *,
            google::protobuf::Empty *
        ) -> grpc::Status override;

        auto ListContacts(
            grpc::ServerContext *,
            const google::protobuf::Empty *,
            api::v1::ListContactsResponse *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::ContactService> contacts_;
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_CONTACT_ENDPOINT_H
