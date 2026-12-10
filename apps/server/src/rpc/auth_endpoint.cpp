#include <krypton/rpc/auth_endpoint.h>

#include <krypton/rpc/middlewares.h>


namespace krypton::server::rpc {

    namespace {

        auto WriteAuthResponse(
            const User &user,
            const std::string &access_token,
            api::v1::AuthResponse &response
        ) -> void {
            response.set_access_token(access_token);
            response.set_user_id(user.id);
            response.set_login(user.login);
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
            const auto &[user, access_token] = auth_->Register(request->login(), request->password());

            WriteAuthResponse(user, access_token, *response);
        });
    }

    auto AuthEndpoint::Login(
        grpc::ServerContext *context,
        const api::v1::LoginRequest *request,
        api::v1::AuthResponse *response
    ) -> grpc::Status {
        return RunPublic("Login", *context, [&] {
            const auto &[user, access_token] = auth_->Login(request->login(), request->password());

            WriteAuthResponse(user, access_token, *response);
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
