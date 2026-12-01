#ifndef KRYPTON_CONFIG_H
#define KRYPTON_CONFIG_H

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>


namespace krypton::server::config {

    struct BrokerConfig {
        std::string host;
        std::uint16_t port;
        std::string username;
        std::string password;
        std::string vhost;
        bool use_quorum_queues;
        std::uint32_t message_ttl_ms;
        std::uint32_t queue_max_bytes;
    };

    struct DatabaseConfig {
        std::string connection_string;
        std::uint32_t pool_size;
    };

    struct NetworkConfig {
        std::string listen_address;
        std::uint32_t max_receive_mb;
        std::filesystem::path certificate;
        std::filesystem::path private_key;
    };

    struct SecurityConfig {
        std::uint32_t token_ttl_minutes;
    };

    struct ApplicationConfig {
        std::string environment;
        BrokerConfig broker;
        DatabaseConfig database;
        NetworkConfig network;
        SecurityConfig security;
    };

    class IConfigLoader {
    public:
        virtual ~IConfigLoader() = default;

    public:
        virtual auto Load(
            const std::filesystem::path &path,
            const std::optional<std::filesystem::path> &overlay
        ) const -> ApplicationConfig = 0;
    };

    class YamlConfigLoader final : public IConfigLoader {
    public:
        auto Load(
            const std::filesystem::path &path,
            const std::optional<std::filesystem::path> &overlay
        ) const -> ApplicationConfig override;
    };

} // namespace krypton::server::config

#endif //KRYPTON_CONFIG_H
