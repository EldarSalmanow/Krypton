#ifndef KRYPTON_RPC_REQUEST_H
#define KRYPTON_RPC_REQUEST_H

#include <krypton/server/models.h>

#include <grpcpp/support/status.h>

#include <exception>


namespace grpc {
    class ServerContext;
}

namespace krypton::server::services {
    class AuthService;
}

namespace krypton::server::rpc {

    auto RequireSession(
        const grpc::ServerContext &context,
        services::AuthService &auth
    ) -> Session;

    auto RequestError(
        const char *method,
        const std::exception &error
    ) -> grpc::Status;

} // namespace krypton::server::rpc

#endif //KRYPTON_RPC_REQUEST_H
