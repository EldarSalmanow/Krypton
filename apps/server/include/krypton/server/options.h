#ifndef KRYPTON_SERVER_OPTIONS_H
#define KRYPTON_SERVER_OPTIONS_H

#include <filesystem>


namespace krypton::server {

    struct CommandLineOptions {
        std::filesystem::path config_path;
        std::optional<std::filesystem::path> overlay_path;
    };

    class CommandLineParser {
    public:
        auto Parse(
            int argc,
            char **argv,
            std::ostream &output
        ) const -> std::optional<CommandLineOptions>;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_OPTIONS_H
