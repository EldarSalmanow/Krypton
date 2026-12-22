#ifndef KRYPTON_CLIENT_AUTH_SERVICE_H
#define KRYPTON_CLIENT_AUTH_SERVICE_H

#include <krypton/client/network/grpc_client.h>


namespace krypton::client::services {

    class AuthService {
    public:
        explicit AuthService(
            NetworkConfig config
        );

    public:
        auto Register(
            const std::string &address,
            const std::string &login,
            const std::string &password
        ) -> Result<api::v1::Contact>;

        auto Login(
            const std::string &address,
            const std::string &login,
            const std::string &password
        ) -> Result<api::v1::Contact>;

        auto Logout() -> Result<>;

    public:
        auto Client() const -> network::GrpcClient *;

    private:
        auto Validate(
            const std::string &address,
            const std::string &login,
            const std::string &password
        ) const -> Result<>;

    private:
        NetworkConfig config_;
        std::unique_ptr<network::GrpcClient> client_;
    };

} // namespace krypton::client::services

#endif //KRYPTON_CLIENT_AUTH_SERVICE_H
