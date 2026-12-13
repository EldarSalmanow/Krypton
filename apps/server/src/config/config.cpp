#include <krypton/config/config.h>

#include <yaml-cpp/yaml.h>

#include <fstream>


namespace krypton::server::config {

    namespace {

        auto ReadFile(
            const std::filesystem::path &path
        ) -> YAML::Node {
            std::ifstream input(path);

            if (!input) {
                throw std::runtime_error("Can`t open configuration file: " + path.string());
            }

            try {
                auto root = YAML::Load(input);

                if (!root.IsMap()) {
                    throw std::runtime_error("Expected a YAML mapping in " + path.string());
                }

                return root;
            } catch (const YAML::Exception &error) {
                throw std::runtime_error("Can`t read " + path.string() + ": " + error.what());
            }
        }

        auto MergeMaps(
            const YAML::Node &base,
            const YAML::Node &overlay
        ) -> YAML::Node {
            YAML::Node result(YAML::NodeType::Map);

            for (const auto &entry : base) {
                result[entry.first] = entry.second;
            }

            for (const auto &entry : overlay) {
                const auto &key = entry.first;

                if (const auto existing = base[key]; existing && existing.IsMap() && entry.second.IsMap()) {
                    result[key] = MergeMaps(existing, entry.second);
                } else {
                    result[key] = entry.second;
                }
            }

            return result;
        }

        auto ReadSection(
            const YAML::Node &root,
            const char *key
        ) -> YAML::Node {
            const auto section = root[key];

            if (!section || !section.IsMap()) {
                throw std::runtime_error(std::string("Expected a configuration mapping: ") + key);
            }

            return section;
        }

        template<typename T>
        auto ReadValue(
            const YAML::Node &section,
            const char *key
        ) -> T {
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

        auto ReadPositive(
            const YAML::Node &section,
            const char *key,
            const std::uint32_t maximum
        ) -> std::uint32_t {
            const auto value = ReadValue<std::int64_t>(section, key);

            if (value < 1 || value > maximum) {
                throw std::runtime_error(std::string("Invalid configuration value: ") + key);
            }

            return static_cast<std::uint32_t>(value);
        }

        auto ApplyEnvironment(
            std::string &target,
            const char *env_var
        ) -> void {
            if (const char *value = std::getenv(env_var); value && *value != '\0') {
                target = value;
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

        ApplicationConfig config {
            .broker = {
                .host = ReadValue<std::string>(broker, "host"),
                .port = static_cast<std::uint16_t>(ReadPositive(broker, "port", std::numeric_limits<std::uint16_t>::max())),
                .username = ReadValue<std::string>(broker, "username"),
                .password = ReadValue<std::string>(broker, "password"),
                .vhost = ReadValue<std::string>(broker, "vhost"),
                .use_quorum_queues = ReadValue<bool>(broker, "use_quorum_queues"),
            },
            .database = {
                .connection_string = ReadValue<std::string>(database, "connection_string"),
                .pool_size = ReadPositive(database, "pool_size", 128)
            },
            .network = {
                .listen_address = ReadValue<std::string>(network, "listen_address"),
                .max_receive_mb = ReadPositive(network, "max_receive_mb", 16)
            },
            .security = {
                .token_ttl_minutes = ReadPositive(security, "token_ttl_minutes", 7 * 24 * 60)
            }
        };

        ApplyEnvironment(config.database.connection_string, "KRYPTON_POSTGRES_DSN");
        ApplyEnvironment(config.broker.password, "KRYPTON_RABBITMQ_PASSWORD");

        if (config.database.connection_string.empty() ||
            config.broker.host.empty() ||
            config.network.listen_address.empty()) {

            throw std::runtime_error("Database, broker and gRPC endpoints must be configured");
        }

        return config;
    }

} // namespace krypton::server::config
