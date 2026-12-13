#include <krypton/server/application.h>

#include <krypton/repositories/contact_repository.h>
#include <krypton/repositories/user_repository.h>
#include <krypton/rpc/auth_endpoint.h>
#include <krypton/rpc/chat_endpoint.h>
#include <krypton/rpc/contact_endpoint.h>
#include <krypton/rpc/notification_endpoint.h>
#include <krypton/rpc/transfer_endpoint.h>
#include <krypton/server/options.h>
#include <krypton/storage/postgres_storage.h>

#include "postgres_schema.h"

#include <boost/di.hpp>
#include <grpcpp/grpcpp.h>
#include <spdlog/spdlog.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include <csignal>


namespace krypton::server {

    namespace {

        std::atomic_flag shutdown_requested{};

        auto RequestShutdown(
            int
        ) -> void {
            shutdown_requested.test_and_set(std::memory_order_relaxed);
        }

        auto MakeInjector(
            const config::ApplicationConfig &config
        ) {
            namespace di = boost::di;

            std::shared_ptr<storage::IPostgresStorage> database = std::make_shared<storage::PostgresStorage>(
                config.database.connection_string, config.database.pool_size
            );
            database->Transaction([] (pqxx::work &tx) {
                tx.exec("SELECT pg_advisory_xact_lock(527688190)");
                tx.exec(POSTGRES_SCHEMA);
            });

            return di::make_injector(
                di::bind<config::BrokerConfig>.to(config.broker),
                di::bind<config::SecurityConfig>.to(config.security),
                di::bind<storage::IPostgresStorage>.to(std::move(database)),
                di::bind<core::IHasher>.to<core::Argon2Hasher>().in(di::singleton),
                di::bind<messaging::IMessageBroker>.to<messaging::RabbitBroker>().in(di::singleton),
                di::bind<messaging::NotificationHub>.in(di::singleton),
                di::bind<services::AuthService>.in(di::singleton)
            );
        }

    } // namespace

    Application::Application(
        config::ApplicationConfig config
    ) : config_(std::move(config)) {}

    auto Application::Create(
        int argc,
        char **argv
    ) -> std::unique_ptr<Application> {
        const auto options = CommandLineParser{}.Parse(argc, argv, std::cout);

        if (!options) {
            return nullptr;
        }

        spdlog::info("Options from command line was parsed");

        const auto config = config::YamlConfigLoader{}.Load(options->config_path, options->overlay_path);

        spdlog::info("Config was parsed");

        return std::make_unique<Application>(config);
    }

    auto Application::Run() -> void {
        using namespace std::chrono_literals;

        // TODO: when setup signals: here or later?
        // TODO: for what?
#ifdef _WIN32
        SetConsoleCtrlHandler(nullptr, FALSE);
#endif

        std::signal(SIGINT, RequestShutdown);
        std::signal(SIGTERM, RequestShutdown);

        const auto injector = MakeInjector(config_);

        std::vector<std::unique_ptr<grpc::Service>> services;
        services.push_back(injector.create<std::unique_ptr<rpc::AuthEndpoint>>());
        services.push_back(injector.create<std::unique_ptr<rpc::ContactEndpoint>>());
        services.push_back(injector.create<std::unique_ptr<rpc::ChatEndpoint>>());
        services.push_back(injector.create<std::unique_ptr<rpc::NotificationEndpoint>>());
        services.push_back(injector.create<std::unique_ptr<rpc::TransferEndpoint>>());

        grpc::ServerBuilder builder;
        builder.AddListeningPort(config_.network.listen_address, grpc::InsecureServerCredentials());

        // TODO: introduce constant?
        builder.SetMaxReceiveMessageSize(static_cast<int>(config_.network.max_receive_mb * 1024 * 1024));

        for (const auto &service : services) {
            builder.RegisterService(service.get());
        }

        const auto server = builder.BuildAndStart();

        if (!server) {
            throw std::runtime_error("Can`t start gRPC server at " + config_.network.listen_address);
        }

        spdlog::info("gRPC server listening at {}", config_.network.listen_address);

        while (!shutdown_requested.test(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(100ms);
        }

        spdlog::info("Stopping gRPC server");

        server->Shutdown(std::chrono::system_clock::now() + 3s);
        server->Wait();
    }

} // namespace krypton::server
