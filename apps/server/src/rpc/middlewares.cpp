#include <krypton/rpc/middlewares.h>

#include <krypton/api/protocol.h>

#include <krypton/server/error.h>
#include <krypton/services/auth_service.h>

#include <pqxx/except>
#include <spdlog/spdlog.h>


namespace krypton::server::rpc {

    namespace {

        auto ThrowIfCancelled(
            const grpc::ServerContext &context
        ) -> void {
            if (context.IsCancelled()) {
                throw Error(ErrorCode::Cancelled, "RPC was cancelled");
            }
        }

        auto Authenticate(
            const grpc::ServerContext &context,
            services::AuthService &auth
        ) -> Session {
            const grpc::string_ref key(api::AUTH_METADATA_KEY.data(), api::AUTH_METADATA_KEY.size());

            const auto [first, last] = context.client_metadata().equal_range(key);

            if (first == last || std::next(first) != last) {
                throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
            }

            const auto &metadata = first->second;

            const auto token = api::ExtractBearerToken({metadata.data(), metadata.size()});
            if (!token) {
                throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
            }

            return auth.Authenticate(std::string(*token));
        }

        auto ToGrpcCode(
            const ErrorCode code
        ) -> grpc::StatusCode {
            switch (code) {
                case ErrorCode::InvalidArgument: {
                    return grpc::StatusCode::INVALID_ARGUMENT;
                }
                case ErrorCode::Unauthenticated: {
                    return grpc::StatusCode::UNAUTHENTICATED;
                }
                case ErrorCode::NotFound: {
                    return grpc::StatusCode::NOT_FOUND;
                }
                case ErrorCode::AlreadyExists: {
                    return grpc::StatusCode::ALREADY_EXISTS;
                }
                case ErrorCode::FailedPrecondition: {
                    return grpc::StatusCode::FAILED_PRECONDITION;
                }
                case ErrorCode::ResourceExhausted: {
                    return grpc::StatusCode::RESOURCE_EXHAUSTED;
                }
                case ErrorCode::Unavailable: {
                    return grpc::StatusCode::UNAVAILABLE;
                }
                case ErrorCode::Cancelled: {
                    return grpc::StatusCode::CANCELLED;
                }
            }

            return grpc::StatusCode::INTERNAL;
        }

        auto MapException(
            const char *method,
            const std::exception &error
        ) -> grpc::Status {
            if (const auto *failure = dynamic_cast<const Error *>(&error)) {
                return {
                    ToGrpcCode(failure->Code()),
                    failure->what()
                };
            }

            if (const auto *invalid = dynamic_cast<const std::invalid_argument *>(&error)) {
                return {
                    grpc::StatusCode::INVALID_ARGUMENT,
                    invalid->what()
                };
            }

            if (dynamic_cast<const pqxx::broken_connection *>(&error)) {
                return {
                    grpc::StatusCode::UNAVAILABLE,
                    "PostgreSQL connection unavailable"
                };
            }

            spdlog::error("{} failed: {}", method, error.what());

            return {
                grpc::StatusCode::INTERNAL,
                "Internal server error"
            };
        }

    } // namespace

    AuthContext::AuthContext(
        const grpc::ServerContext &grpc_context,
        services::AuthService &auth_service,
        Session initial_session
    ) : grpc(grpc_context),
        auth(auth_service),
        session(std::move(initial_session)),
        last_refresh_(std::chrono::steady_clock::now()) {}

    auto AuthContext::CheckCancelled() const -> void {
        ThrowIfCancelled(grpc);
    }

    auto AuthContext::Refresh() -> const Session & {
        CheckCancelled();

        session = auth.Authenticate(session.token);

        last_refresh_ = std::chrono::steady_clock::now();

        return session;
    }

    auto AuthContext::RefreshIf(
        bool force,
        std::chrono::milliseconds interval
    ) -> const Session & {
        if (force) {
            Refresh();
        } else {
            RefreshIfDue(interval);
        }
    }

    auto AuthContext::RefreshIfDue(
        std::chrono::milliseconds interval
    ) -> const Session & {
        CheckCancelled();

        if (std::chrono::steady_clock::now() - last_refresh_ >= interval) {
            session = auth.Authenticate(session.token);

            last_refresh_ = std::chrono::steady_clock::now();
        }

        return session;
    }

    auto RunPublic(
        const char *method,
        const grpc::ServerContext &context,
        const std::function<void()> &handler
    ) -> grpc::Status {
        try {
            ThrowIfCancelled(context);

            handler();

            return grpc::Status::OK;
        } catch (const std::exception &error) {
            return MapException(method, error);
        } catch (...) {
            spdlog::error("{} failed with unknown exception", method);

            return {
                grpc::StatusCode::INTERNAL,
                "Internal server error"
            };
        }
    }

    auto RunAuthorized(
        const char *method,
        const grpc::ServerContext &context,
        services::AuthService &auth,
        const std::function<void(AuthContext &)> &handler
    ) -> grpc::Status {
        return RunPublic(method, context, [&] {
            AuthContext auth_context(context, auth, Authenticate(context, auth));

            handler(auth_context);
        });
    }

} // namespace krypton::server::rpc
