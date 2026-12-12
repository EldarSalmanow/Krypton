#include <krypton/rpc/middlewares.h>

#include <krypton/api/protocol.h>

#include <krypton/server/error.h>
#include <krypton/services/auth_service.h>

#include <pqxx/except>
#include <spdlog/spdlog.h>

#include <iterator>
#include <stdexcept>
#include <string_view>

namespace krypton::server::rpc {
    namespace {

        auto ToGrpcCode(ErrorCode code) -> grpc::StatusCode {
            switch (code) {
                case ErrorCode::InvalidArgument: return grpc::StatusCode::INVALID_ARGUMENT;
                case ErrorCode::Unauthenticated: return grpc::StatusCode::UNAUTHENTICATED;
                case ErrorCode::NotFound: return grpc::StatusCode::NOT_FOUND;
                case ErrorCode::AlreadyExists: return grpc::StatusCode::ALREADY_EXISTS;
                case ErrorCode::FailedPrecondition: return grpc::StatusCode::FAILED_PRECONDITION;
                case ErrorCode::ResourceExhausted: return grpc::StatusCode::RESOURCE_EXHAUSTED;
                case ErrorCode::Unavailable: return grpc::StatusCode::UNAVAILABLE;
                case ErrorCode::Cancelled: return grpc::StatusCode::CANCELLED;
            }
            return grpc::StatusCode::INTERNAL;
        }

    } // namespace

    auto AuthContext::CheckCancelled() const -> void {
        detail::ThrowIfCancelled(grpc);
    }

    auto AuthContext::Refresh() -> const Session & {
        detail::ThrowIfCancelled(grpc);
        session = detail::Authenticate(grpc, auth);
        return session;
    }

    namespace detail {

        auto ThrowIfCancelled(const grpc::ServerContext &context) -> void {
            if (context.IsCancelled()) {
                throw Error(ErrorCode::Cancelled, "RPC was cancelled");
            }
        }

        auto Authenticate(
            const grpc::ServerContext &context,
            services::AuthService &auth
        ) -> Session {
            const auto [first, last] = context.client_metadata().equal_range(api::AUTH_METADATA_KEY.data());
            if (first == last || std::next(first) != last) {
                throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
            }

            const auto &metadata = first->second;
            const auto token = api::ExtractBearerToken({metadata.data(), metadata.size()});
            if (!token) {
                throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
            }

            return auth.Authenticate(token->data());
        }

        auto MapException(
            const char *method,
            const std::exception &error
        ) -> grpc::Status {
            if (const auto *failure = dynamic_cast<const Error *>(&error)) {
                return {ToGrpcCode(failure->Code()), failure->what()};
            }
            if (const auto *invalid = dynamic_cast<const std::invalid_argument *>(&error)) {
                return {grpc::StatusCode::INVALID_ARGUMENT, invalid->what()};
            }
            if (dynamic_cast<const pqxx::broken_connection *>(&error)) {
                return {grpc::StatusCode::UNAVAILABLE, "PostgreSQL connection unavailable"};
            }

            spdlog::error("{} failed: {}", method, error.what());
            return {grpc::StatusCode::INTERNAL, "Internal server error"};
        }

    } // namespace detail
} // namespace krypton::server::rpc
