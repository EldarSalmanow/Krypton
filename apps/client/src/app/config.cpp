#include <krypton/client/app/config.h>

#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <yaml-cpp/yaml.h>

#include <limits>


namespace krypton::client {

    namespace {

        template<typename T>
        auto Read(
            const YAML::Node &node,
            T &value
        ) -> void {
            if (node) {
                value = node.as<T>();
            }
        }

        auto Read(
            const YAML::Node &node,
            std::chrono::seconds &value
        ) -> void {
            if (node) {
                value = std::chrono::seconds(node.as<int>());
            }
        }

        auto Apply(
            ApplicationConfig &config,
            const std::filesystem::path &path
        ) -> Result<> {
            QFile file(path);

            if (!file.open(QIODevice::ReadOnly)) {
                return Fail(ErrorCode::Storage, file.errorString().toStdString());
            }

            try {
                const auto root = YAML::Load(file.readAll().toStdString());

                if (!root.IsMap()) {
                    return Fail(ErrorCode::InvalidArgument, "Ожидалась конфигурация YAML");
                }

                if (const auto network = root["network"]) {
                    auto &settings = config.network;
                    Read(network["address"], settings.address);
                    Read(network["request_timeout_seconds"], settings.request_timeout);
                    Read(network["upload_timeout_seconds"], settings.upload_timeout);
                }

                if (const auto history = root["history"]) {
                    if (history["directory"]) {
                        config.history.directory = QFileInfo(QString::fromStdString(history["directory"].as<std::string>())).filesystemFilePath();
                    }

                    Read(history["page_size"], config.history.page_size);
                }

                if (const auto transfers = root["transfers"]) {
                    Read(transfers["max_incoming"], config.transfers.max_incoming);
                    Read(transfers["timeout_seconds"], config.transfers.timeout);
                }

                if (const auto logging = root["logging"]) {
                    auto &settings = config.logging;
                    Read(logging["level"], settings.level);
                    Read(logging["file"], settings.file);
                    Read(logging["console"], settings.console);
                }

                return {};
            } catch (const YAML::Exception &error) {
                return Fail(ErrorCode::InvalidArgument, "Ошибка YAML, строка " + std::to_string(error.mark.line + 1));
            }
        }

    } // namespace

    auto LoadConfig(
        const std::filesystem::path &path,
        const std::filesystem::path &overlay
    ) -> Result<ApplicationConfig> {
        ApplicationConfig config;
        config.history.directory = QFileInfo(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filesystemFilePath();

        for (const auto &file : {path, overlay}) {
            if (!file.empty()) {
                auto result = Apply(config, file).map_error([&] (const Error &error) {
                    return Error{error.code, QFileInfo(file).filePath().toStdString() + " — " + error.message};
                });

                if (!result) {
                    return tl::make_unexpected(result.error());
                }
            }
        }

        if (config.network.address.empty() || config.network.request_timeout.count() <= 0 ||
            config.network.upload_timeout.count() <= 0 || config.history.directory.empty() ||
            config.history.page_size == 0 || config.history.page_size >= std::numeric_limits<int>::max() ||
            config.transfers.max_incoming == 0 || config.transfers.timeout.count() <= 0) {
            return Fail(ErrorCode::InvalidArgument, "Некорректные параметры клиента");
        }

        return config;
    }

} // namespace krypton::client
