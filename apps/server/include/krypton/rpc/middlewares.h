#ifndef KRYPTON_SERVER_MIDDLEWARES_H
#define KRYPTON_SERVER_MIDDLEWARES_H

#include <krypton/repositories/models.h>

#include <grpcpp/server_context.h>
#include <grpcpp/support/status.h>

#include <exception>
#include <utility>


namespace krypton::server::services {

    class AuthService;

}

namespace krypton::server::rpc {

    struct AuthContext {
        auto CheckCancelled() const -> void;

        auto Refresh() -> const Session &;

        const grpc::ServerContext &grpc;
        services::AuthService &auth;
        Session session;
    };

    namespace detail {

        auto ThrowIfCancelled(
            const grpc::ServerContext &context
        ) -> void;

        auto Authenticate(
            const grpc::ServerContext &context,
            services::AuthService &auth
        ) -> Session;

        auto MapException(
            const char *method,
            const std::exception &error
        ) -> grpc::Status;

    } // namespace detail

    template<typename Handler>
    auto RunPublic(
        const char *method,
        const grpc::ServerContext &context,
        Handler &&handler
    ) -> grpc::Status {
        try {
            detail::ThrowIfCancelled(context);

            std::forward<Handler>(handler)();

            return grpc::Status::OK;
        } catch (const std::exception &error) {
            return detail::MapException(method, error);
        }
    }

    template<typename Handler>
    auto RunAuthorized(
        const char *method,
        const grpc::ServerContext &context,
        services::AuthService &auth,
        Handler &&handler
    ) -> grpc::Status {
        return RunPublic(method, context, [&] {
            AuthContext ctx {
                .grpc = context,
                .auth = auth,
                .session = detail::Authenticate(context, auth)
            };

            std::forward<Handler>(handler)(ctx);
        });
    }

} // namespace krypton::server::rpc

#endif //KRYPTON_SERVER_MIDDLEWARES_H
