#ifndef KRYPTON_CLIENT_CONFIG_H
#define KRYPTON_CLIENT_CONFIG_H

#include <krypton/client/utils/result.h>

#include <chrono>
#include <filesystem>


namespace krypton::client {

    struct NetworkConfig {
        std::string address = "127.0.0.1:50051";
        std::chrono::seconds request_timeout{8};
        std::chrono::seconds upload_timeout{300};
    };

    struct HistoryConfig {
        std::filesystem::path directory;
        std::size_t page_size = 50;
    };

    struct TransferConfig {
        std::size_t max_incoming = 4;
        std::chrono::seconds timeout{60};
    };

    struct LoggingConfig {
        std::string level = "info";
        bool console = true;
        bool file = false;
    };

    struct ApplicationConfig {
        NetworkConfig network;
        HistoryConfig history;
        TransferConfig transfers;
        LoggingConfig logging;
    };

    auto LoadConfig(
        const std::filesystem::path &path,
        const std::filesystem::path &overlay
    ) -> Result<ApplicationConfig>;

} // namespace krypton::client

#endif //KRYPTON_CLIENT_CONFIG_H
