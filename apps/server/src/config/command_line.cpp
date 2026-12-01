#include <krypton/config/command_line.h>

#include <args.hxx>

#include <ostream>
#include <stdexcept>
#include <string>


namespace krypton::server::config {
    auto CommandLineParser::Parse(
        int argc, const char *const *argv, std::ostream &output
    ) const -> std::optional<CommandLineOptions> {
        args::ArgumentParser parser("Krypton server");
        parser.helpParams.addDefault = true;
        args::HelpFlag help(parser, "help", "Show this help message", {'h', "help"});
        args::ValueFlag<std::string> config(
            parser, "file", "Base YAML configuration",
            {'c', "config"}, "apps/server/configs/server.yml", args::Options::Single
        );
        args::ValueFlag<std::string> overlay(
            parser, "file", "YAML configuration with overrides", {'o', "overlay"}, args::Options::Single
        );
        args::Positional<std::string> config_path(parser, "base-config.yml", "Base YAML configuration");
        args::Positional<std::string> overlay_path(parser, "overlay.yml", "YAML configuration with overrides");

        try {
            parser.ParseCLI(argc, argv);
        } catch (const args::Help &) {
            output << parser;
            return std::nullopt;
        } catch (const args::Error &error) {
            throw std::invalid_argument(std::string(error.what()) + ". Run krypton_server --help for usage.");
        }
        if ((config && config_path) || (overlay && overlay_path)) {
            throw std::invalid_argument("Each configuration path can be specified only once");
        }

        CommandLineOptions options{config_path ? args::get(config_path) : args::get(config), std::nullopt};
        if (overlay || overlay_path) {
            options.overlay_path.emplace(overlay_path ? args::get(overlay_path) : args::get(overlay));
        }
        return options;
    }

} // namespace krypton::server::config
