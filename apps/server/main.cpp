#include <krypton/config/command_line.h>
#include <krypton/config/config.h>
#include <krypton/repositories/postgres_store.h>
#include <krypton/rpc/server.h>

#include <boost/di.hpp>
#include <spdlog/spdlog.h>

#include <cstdlib>
#include <iostream>


namespace krypton::server {
    namespace {
        auto MakeInjector(const config::ApplicationConfig &config) {
            namespace di = boost::di;

            const auto store = std::make_shared<repositories::PostgresStore>(config.database);
            return di::make_injector(
                di::bind<domain::IUserRepository>.to(std::static_pointer_cast<domain::IUserRepository>(store)),
                di::bind<domain::IContactRepository>.to(std::static_pointer_cast<domain::IContactRepository>(store)),
                di::bind<domain::IChatRepository>.to(std::static_pointer_cast<domain::IChatRepository>(store)),
                di::bind<config::BrokerConfig>.to(config.broker),
                di::bind<config::NetworkConfig>.to(config.network),
                di::bind<config::SecurityConfig>.to(config.security),
                di::bind<security::IPasswordHasher>.to<security::Argon2PasswordHasher>().in(di::singleton),
                di::bind<security::ISessionTokens>.to<security::SessionTokens>().in(di::singleton),
                di::bind<broker::ICipherBroker>.to<broker::RabbitBroker>().in(di::singleton),
                di::bind<services::EventHub>.in(di::singleton),
                di::bind<services::AuthService>.in(di::singleton)
            );
        }
    } // namespace
} // namespace krypton::server

int main(
    int argc,
    char **argv
) {
    namespace server = krypton::server;

    try {
        const auto options = server::config::CommandLineParser{}.Parse(argc, argv, std::cout);
        if (!options) {
            return EXIT_SUCCESS;
        }

        const auto config = server::config::YamlConfigLoader{}.Load(options->config_path, options->overlay_path);
        spdlog::info("Starting Krypton in {} environment", config.environment);
        const auto injector = server::MakeInjector(config);
        injector.create<std::unique_ptr<server::rpc::Server>>()->Run();
        return EXIT_SUCCESS;
    } catch (const std::exception &error) {
        spdlog::critical("Krypton server failed: {}", error.what());
        return EXIT_FAILURE;
    }
}
