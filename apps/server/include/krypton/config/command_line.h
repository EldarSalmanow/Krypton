#ifndef KRYPTON_COMMAND_LINE_H
#define KRYPTON_COMMAND_LINE_H

#include <filesystem>
#include <iosfwd>
#include <optional>


namespace krypton::server::config {

    struct CommandLineOptions {
        std::filesystem::path config_path;
        std::optional<std::filesystem::path> overlay_path;
    };

    class CommandLineParser {
    public:
        auto Parse(
            int argc,
            const char *const *argv,
            std::ostream &output
        ) const
            -> std::optional<CommandLineOptions>;
    };

} // namespace krypton::server::config

#endif //KRYPTON_COMMAND_LINE_H
