#include <krypton/server/application.h>

#include <krypton/config/command_line.h>
#include <krypton/repositories/chat_repository.h>
#include <krypton/repositories/contact_repository.h>
#include <krypton/repositories/user_repository.h>
#include <krypton/rpc/auth_endpoint.h>
#include <krypton/rpc/chat_endpoint.h>
#include <krypton/rpc/contact_endpoint.h>
#include <krypton/storage/postgres_storage.h>

#include "postgres_schema.h"

#include <boost/di.hpp>
#include <grpcpp/grpcpp.h>
#include <spdlog/spdlog.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <thread>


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
            database->Transaction([](pqxx::work &tx) {
                tx.exec("SELECT pg_advisory_xact_lock(527688190)");
                tx.exec(POSTGRES_SCHEMA);
            });

            return di::make_injector(
                di::bind<config::BrokerConfig>.to(config.broker),
                di::bind<config::SecurityConfig>.to(config.security),
                di::bind<storage::IPostgresStorage>.to(std::move(database)),
                di::bind<core::IHasher>.to<core::Argon2Hasher>().in(di::singleton),
                di::bind<events::ICipherBroker>.to<events::RabbitBroker>().in(di::singleton),
                di::bind<events::EventSubscriptions>.in(di::singleton),
                di::bind<services::AuthService>.in(di::singleton)
            );
        }
    } // namespace

    Application::Application() = default;
    Application::~Application() = default;

    auto Application::Create(
        int argc,
        char **argv
    ) -> std::unique_ptr<Application> {
        const auto options = config::CommandLineParser{}.Parse(argc, argv, std::cout);
        if (!options) {
            return nullptr;
        }

        const auto config = config::YamlConfigLoader{}.Load(options->config_path, options->overlay_path);
        spdlog::info("Starting Krypton in {} environment", config.environment);

        const auto injector = MakeInjector(config);
        auto application = std::unique_ptr<Application>(new Application);
        application->services_.push_back(injector.create<std::unique_ptr<rpc::AuthEndpoint>>());
        application->services_.push_back(injector.create<std::unique_ptr<rpc::ContactEndpoint>>());
        application->services_.push_back(injector.create<std::unique_ptr<rpc::ChatEndpoint>>());

        grpc::ServerBuilder builder;
        builder.AddListeningPort(config.network.listen_address, grpc::InsecureServerCredentials());
        builder.SetMaxReceiveMessageSize(static_cast<int>(config.network.max_receive_mb * 1024 * 1024));
        for (const auto &service : application->services_) {
            builder.RegisterService(service.get());
        }

#ifdef _WIN32
        SetConsoleCtrlHandler(nullptr, FALSE);
#endif
        std::signal(SIGINT, RequestShutdown);
        std::signal(SIGTERM, RequestShutdown);
        application->server_ = builder.BuildAndStart();
        if (!application->server_) {
            throw std::runtime_error("Cannot start gRPC server at " + config.network.listen_address);
        }
        spdlog::info("gRPC server listening at {}", config.network.listen_address);
        return application;
    }

    auto Application::Run() -> void {
        using namespace std::chrono_literals;

        while (!shutdown_requested.test(std::memory_order_relaxed)) {
            std::this_thread::sleep_for(100ms);
        }
        spdlog::info("Stopping gRPC server");
        server_->Shutdown(std::chrono::system_clock::now() + 3s);
        server_->Wait();
    }

} // namespace krypton::server
