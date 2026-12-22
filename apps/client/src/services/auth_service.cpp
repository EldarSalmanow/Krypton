#include <krypton/client/services/auth_service.h>

#include <krypton/api/validation.h>


namespace krypton::client::services {

    AuthService::AuthService(
        NetworkConfig config
    ) : config_(std::move(config)) {}

    auto AuthService::Register(
        const std::string &address,
        const std::string &login,
        const std::string &password
    ) -> Result<api::v1::Contact> {
        if (auto valid = Validate(address, login, password); !valid) {
            return tl::make_unexpected(valid.error());
        }

        auto client = std::make_unique<network::GrpcClient>(address, config_);
        auto account = client->Register(login, password);

        if (account) {
            client_ = std::move(client);
        }

        return account;
    }

    auto AuthService::Login(
        const std::string &address,
        const std::string &login,
        const std::string &password
    ) -> Result<api::v1::Contact> {
        if (auto valid = Validate(address, login, password); !valid) {
            return tl::make_unexpected(valid.error());
        }

        auto client = std::make_unique<network::GrpcClient>(address, config_);
        auto account = client->Login(login, password);

        if (account) {
            client_ = std::move(client);
        }

        return account;
    }

    auto AuthService::Logout() -> Result<> {
        if (!client_) {
            return {};
        }

        const auto client = std::move(client_);

        return client->Logout();
    }

    auto AuthService::Client() const -> network::GrpcClient * {
        return client_.get();
    }

    auto AuthService::Validate(
        const std::string &address,
        const std::string &login,
        const std::string &password
    ) const -> Result<> {
        if (client_) {
            return Fail(ErrorCode::NotReady, "Вход уже выполнен");
        }

        if (address.empty() || !api::IsValidLogin(login) || !api::IsValidPassword(password)) {
            return Fail(ErrorCode::InvalidArgument, "Проверьте адрес, логин и пароль");
        }

        return {};
    }

} // namespace krypton::client::services
