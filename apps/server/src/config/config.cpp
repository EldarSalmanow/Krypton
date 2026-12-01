#include <krypton/config/config.h>

#include <yaml-cpp/yaml.h>

#include <cstdlib>
#include <fstream>
#include <limits>
#include <stdexcept>


namespace krypton::server::config {
    namespace {
        auto ReadFile(const std::filesystem::path &path) -> YAML::Node {
            std::ifstream input(path);
            if (!input) {
                throw std::runtime_error("Cannot open configuration file: " + path.string());
            }
            try {
                auto root = YAML::Load(input);
                if (!root.IsMap()) {
                    throw std::runtime_error("Expected a YAML mapping in " + path.string());
                }
                return root;
            } catch (const YAML::Exception &error) {
                throw std::runtime_error("Cannot read " + path.string() + ": " + error.what());
            }
        }

        auto MergeMaps(const YAML::Node &base, const YAML::Node &overlay, bool merge_sections = true) -> YAML::Node {
            YAML::Node result(YAML::NodeType::Map);
            for (const auto &entry : base) {
                const auto key = entry.first.as<std::string>();
                if (!overlay[key]) {
                    result[key] = entry.second;
                }
            }
            for (const auto &entry : overlay) {
                const auto key = entry.first.as<std::string>();
                const auto original = base[key];
                if (merge_sections && original && original.IsMap() && entry.second.IsMap()) {
                    result[key] = MergeMaps(original, entry.second, false);
                } else {
                    result[key] = entry.second;
                }
            }
            return result;
        }

        auto ReadSection(const YAML::Node &root, const char *key) -> YAML::Node {
            const auto section = root[key];
            if (!section || !section.IsMap()) {
                throw std::runtime_error(std::string("Expected a configuration mapping: ") + key);
            }
            return section;
        }

        template<typename T>
        auto ReadValue(const YAML::Node &section, const char *key) -> T {
            const auto value = section[key];
            if (!value || !value.IsScalar()) {
                throw std::runtime_error(std::string("Expected a configuration value: ") + key);
            }
            try {
                return value.as<T>();
            } catch (const YAML::Exception &error) {
                throw std::runtime_error(std::string("Invalid configuration value for ") + key + ": " + error.what());
            }
        }

        auto ReadPositive(const YAML::Node &section, const char *key, std::uint32_t maximum) -> std::uint32_t {
            const auto value = ReadValue<std::int64_t>(section, key);
            if (value < 1 || value > maximum) {
                throw std::runtime_error(std::string("Invalid configuration value: ") + key);
            }
            return static_cast<std::uint32_t>(value);
        }

        auto ApplyEnvironment(std::string &value, const char *variable) -> void {
            if (const auto *override_value = std::getenv(variable)) {
                value = override_value;
            }
        }
    } // namespace

    auto YamlConfigLoader::Load(
        const std::filesystem::path &path,
        const std::optional<std::filesystem::path> &overlay
    ) const -> ApplicationConfig {
        const auto base = ReadFile(path);
        const auto root = overlay ? MergeMaps(base, ReadFile(*overlay)) : base;

        const auto broker = ReadSection(root, "broker");
        const auto database = ReadSection(root, "database");
        const auto network = ReadSection(root, "network");
        const auto security = ReadSection(root, "security");

        ApplicationConfig config{
            ReadValue<std::string>(root, "environment"),
            {
                ReadValue<std::string>(broker, "host"),
                static_cast<std::uint16_t>(ReadPositive(broker, "port", std::numeric_limits<std::uint16_t>::max())),
                ReadValue<std::string>(broker, "username"),
                ReadValue<std::string>(broker, "password"),
                ReadValue<std::string>(broker, "vhost"),
                ReadValue<bool>(broker, "use_quorum_queues"),
                ReadPositive(broker, "message_ttl_ms", std::numeric_limits<std::int32_t>::max()),
                ReadPositive(broker, "queue_max_bytes", std::numeric_limits<std::int32_t>::max())
            },
            { ReadValue<std::string>(database, "connection_string"), ReadPositive(database, "pool_size", 128) },
            {
                ReadValue<std::string>(network, "listen_address"), ReadPositive(network, "max_receive_mb", 16),
                ReadValue<std::string>(network, "certificate"), ReadValue<std::string>(network, "private_key")
            },
            { ReadPositive(security, "token_ttl_minutes", 7 * 24 * 60) }
        };
        ApplyEnvironment(config.database.connection_string, "KRYPTON_POSTGRES_DSN");
        ApplyEnvironment(config.broker.password, "KRYPTON_RABBITMQ_PASSWORD");
        if (config.database.connection_string.empty() || config.broker.host.empty() ||
            config.network.listen_address.empty()) {
            throw std::runtime_error("Database, broker and gRPC endpoints must be configured");
        }
        if (config.network.certificate.empty() != config.network.private_key.empty()) {
            throw std::runtime_error("gRPC TLS requires both a certificate and a private key");
        }
        return config;
    }

} // namespace krypton::server::config
