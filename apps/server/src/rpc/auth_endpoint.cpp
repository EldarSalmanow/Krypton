#include <krypton/rpc/auth_endpoint.h>

#include "request.h"


namespace krypton::server::rpc {
    namespace {
        namespace wire = api::v1;

        auto WriteAuth(
            const AuthResult &result,
            wire::AuthResponse &response
        ) -> void {
            response.set_access_token(result.access_token);
            response.set_user_id(result.user.id);
            response.set_login(result.user.login);
        }
    } // namespace

    AuthEndpoint::AuthEndpoint(
        std::shared_ptr<services::AuthService> auth
    ) : auth_(std::move(auth)) {}

    auto AuthEndpoint::Register(
        grpc::ServerContext *,
        const wire::AuthRequest *request,
        wire::AuthResponse *response
    ) -> grpc::Status try {
        WriteAuth(auth_->Register(request->login(), request->password()), *response);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("Register", error);
    }

    auto AuthEndpoint::Login(
        grpc::ServerContext *,
        const wire::AuthRequest *request,
        wire::AuthResponse *response
    ) -> grpc::Status try {
        WriteAuth(auth_->Login(request->login(), request->password()), *response);
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("Login", error);
    }

    auto AuthEndpoint::Logout(
        grpc::ServerContext *context,
        const wire::Empty *,
        wire::Empty *
    ) -> grpc::Status try {
        auth_->Logout(RequireSession(*context, *auth_));
        return grpc::Status::OK;
    } catch (const std::exception &error) {
        return RequestError("Logout", error);
    }

} // namespace krypton::server::rpc
