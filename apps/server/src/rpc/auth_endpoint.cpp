#include <krypton/rpc/auth_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        auto WriteAuthResponse(
            const Session &session,
            api::v1::AuthResponse &response
        ) -> void {
            response.set_access_token(session.token);
            response.set_user_id(session.user.id);
            response.set_login(session.user.login);
        }

    } // namespace

    AuthEndpoint::AuthEndpoint(
        std::shared_ptr<services::AuthService> auth
    ) : auth_(std::move(auth)) {}

    auto AuthEndpoint::Register(
        grpc::ServerContext *context,
        const api::v1::RegisterRequest *request,
        api::v1::AuthResponse *response
    ) -> grpc::Status {
        return RunPublic("Register", *context, [&] {
            WriteAuthResponse(auth_->Register(request->login(), request->password()), *response);
        });
    }

    auto AuthEndpoint::Login(
        grpc::ServerContext *context,
        const api::v1::LoginRequest *request,
        api::v1::AuthResponse *response
    ) -> grpc::Status {
        return RunPublic("Login", *context, [&] {
            WriteAuthResponse(auth_->Login(request->login(), request->password()), *response);
        });
    }

    auto AuthEndpoint::Logout(
        grpc::ServerContext *context,
        const google::protobuf::Empty *,
        google::protobuf::Empty *
    ) -> grpc::Status {
        return RunAuthorized("Logout", *context, *auth_, [&] (const AuthContext &auth_context) {
            auth_->Logout(auth_context.session);
        });
    }

} // namespace krypton::server::rpc
