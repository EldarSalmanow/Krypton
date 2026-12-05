#ifndef KRYPTON_AUTH_ENDPOINT_H
#define KRYPTON_AUTH_ENDPOINT_H

#include <krypton/services/auth_service.h>

#include "auth.grpc.pb.h"


namespace krypton::server::rpc {

    class AuthEndpoint final : public api::v1::AuthService::Service {
    public:
        explicit AuthEndpoint(
            std::shared_ptr<services::AuthService> auth
        );

        auto Register(
            grpc::ServerContext *,
            const api::v1::AuthRequest *,
            api::v1::AuthResponse *
        ) -> grpc::Status override;
        auto Login(
            grpc::ServerContext *,
            const api::v1::AuthRequest *,
            api::v1::AuthResponse *
        ) -> grpc::Status override;
        auto Logout(
            grpc::ServerContext *,
            const api::v1::Empty *,
            api::v1::Empty *
        ) -> grpc::Status override;

    private:
        std::shared_ptr<services::AuthService> auth_;
    };

} // namespace krypton::server::rpc

#endif //KRYPTON_AUTH_ENDPOINT_H
