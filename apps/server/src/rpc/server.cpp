#include <boost/asio/io_context.hpp>
#include <boost/asio/signal_set.hpp>

#include <krypton/rpc/server.h>

#include <grpcpp/grpcpp.h>
#include <spdlog/spdlog.h>

#include <csignal>
#include <fstream>
#include <iterator>


namespace krypton::server::rpc {
    namespace {
        auto ReadPem(const std::filesystem::path &path) -> std::string {
            std::ifstream input(path, std::ios::binary);
            if (!input) {
                throw std::runtime_error("Cannot open TLS file: " + path.string());
            }
            return { std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>() };
        }

        auto MakeCredentials(const config::NetworkConfig &config) -> std::shared_ptr<grpc::ServerCredentials> {
            if (config.certificate.empty()) {
                if (!config.listen_address.starts_with("127.0.0.1:") && !config.listen_address.starts_with("[::1]:")) {
                    throw std::runtime_error("TLS is required for a non-loopback gRPC listener");
                }
                return grpc::InsecureServerCredentials();
            }
            grpc::SslServerCredentialsOptions options;
            options.pem_key_cert_pairs.push_back({ ReadPem(config.private_key), ReadPem(config.certificate) });
            return grpc::SslServerCredentials(options);
        }
    } // namespace

    Server::Server(
        config::NetworkConfig config, std::shared_ptr<AuthEndpoint> auth,
        std::shared_ptr<ContactEndpoint> contacts, std::shared_ptr<ChatEndpoint> chats
    ) : config_(std::move(config)), auth_(std::move(auth)), contacts_(std::move(contacts)), chats_(std::move(chats)) {}

    auto Server::Run() -> void {
        grpc::ServerBuilder builder;
        builder.AddListeningPort(config_.listen_address, MakeCredentials(config_));
        builder.SetMaxReceiveMessageSize(static_cast<int>(config_.max_receive_mb * 1024 * 1024));
        builder.RegisterService(auth_.get());
        builder.RegisterService(contacts_.get());
        builder.RegisterService(chats_.get());
        auto server = builder.BuildAndStart();
        if (!server) {
            throw std::runtime_error("Cannot start gRPC server at " + config_.listen_address);
        }

        boost::asio::io_context io;
        boost::asio::signal_set signals(io, SIGINT, SIGTERM);
        signals.async_wait([&server](const boost::system::error_code &error, int) {
            if (!error) {
                spdlog::info("Stopping gRPC server");
                server->Shutdown(std::chrono::system_clock::now() + std::chrono::seconds(3));
            }
        });
        spdlog::info("gRPC server listening at {}", config_.listen_address);
        io.run();
        server->Wait();
    }

} // namespace krypton::server::rpc
