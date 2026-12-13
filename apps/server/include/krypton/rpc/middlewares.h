#ifndef KRYPTON_SERVER_MIDDLEWARES_H
#define KRYPTON_SERVER_MIDDLEWARES_H

#include <krypton/repositories/models.h>

#include <grpcpp/server_context.h>
#include <grpcpp/support/status.h>


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    // TODO: move public fields to private
    class AuthContext {
    public:
        AuthContext(
            const grpc::ServerContext &grpc_context,
            services::AuthService &auth_service,
            Session initial_session
        );

    public:
        auto CheckCancelled() const -> void;

        auto Refresh() -> const Session &;

        auto RefreshIf(
            bool force,
            std::chrono::milliseconds interval
        ) -> const Session &;

        auto RefreshIfDue(
            std::chrono::milliseconds interval
        ) -> const Session &;

    public:
        const grpc::ServerContext &grpc;
        services::AuthService &auth;
        Session session;

    private:
        std::chrono::steady_clock::time_point last_refresh_;
    };

    auto RunPublic(
        const char *method,
        const grpc::ServerContext &context,
        const std::function<void()> &handler
    ) -> grpc::Status;

    auto RunAuthorized(
        const char *method,
        const grpc::ServerContext &context,
        services::AuthService &auth,
        const std::function<void(AuthContext &)> &handler
    ) -> grpc::Status;

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_MIDDLEWARES_H
