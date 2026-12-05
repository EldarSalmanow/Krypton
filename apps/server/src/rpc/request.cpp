#include "request.h"

#include <krypton/server/error.h>
#include <krypton/services/auth_service.h>

#include <grpcpp/server_context.h>
#include <pqxx/except>
#include <spdlog/spdlog.h>

#include <iterator>
#include <string_view>


namespace krypton::server::rpc {
    namespace {
        auto ToGrpcCode(
            ErrorCode code
        ) -> grpc::StatusCode {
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

    auto RequireSession(
        const grpc::ServerContext &context,
        services::AuthService &auth
    ) -> Session {
        constexpr std::string_view PREFIX = "Bearer ";
        const auto [first, last] = context.client_metadata().equal_range("authorization");
        if (first == last || std::next(first) != last) {
            throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
        }
        const auto &metadata = first->second;
        const std::string_view value(metadata.data(), metadata.size());
        if (!value.starts_with(PREFIX)) {
            throw Error(ErrorCode::Unauthenticated, "Bearer token is required");
        }
        return auth.Authenticate(value.substr(PREFIX.size()));
    }

    auto RequestError(
        const char *method,
        const std::exception &error
    ) -> grpc::Status {
        if (const auto *failure = dynamic_cast<const Error *>(&error)) {
            return { ToGrpcCode(failure->Code()), failure->what() };
        }
        if (dynamic_cast<const pqxx::broken_connection *>(&error)) {
            return { grpc::StatusCode::UNAVAILABLE, "PostgreSQL connection unavailable" };
        }
        spdlog::error("{} failed: {}", method, error.what());
        return { grpc::StatusCode::INTERNAL, "Internal server error" };
    }

} // namespace krypton::server::rpc
