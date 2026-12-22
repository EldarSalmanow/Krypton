#include "logging.h"

#include <QDir>
#include <QStandardPaths>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <vector>


namespace krypton::client {

    auto InitializeLogging(
        const LoggingConfig &config
    ) -> Result<> {
        const auto level = spdlog::level::from_str(config.level);

        if (level == spdlog::level::off && config.level != "off") {
            return Fail(ErrorCode::InvalidArgument, "Неизвестный уровень логирования");
        }

        std::vector<spdlog::sink_ptr> sinks;

        if (config.console) {
            sinks.push_back(std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        }

        if (config.file) {
            const auto directory = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);

            if (directory.isEmpty() || !QDir{}.mkpath(directory)) {
                return Fail(ErrorCode::Storage, "Не удалось создать папку журнала");
            }

            const auto path = QDir(directory).filePath("client.log").toStdString();
            sinks.push_back(std::make_shared<spdlog::sinks::rotating_file_sink_mt>(path, 1024 * 1024, 3));
        }

        auto logger = std::make_shared<spdlog::logger>("client", sinks.begin(), sinks.end());
        logger->set_level(level);
        logger->set_pattern("[%H:%M:%S] [%n] [%l] %v");
        logger->flush_on(spdlog::level::warn);
        spdlog::set_default_logger(std::move(logger));

        return {};
    }

} // namespace krypton::client
