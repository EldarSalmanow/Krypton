#include <krypton/server/options.h>

#include <args.hxx>

#include <stdexcept>
#include <string>


namespace krypton::server {

    // TODO: remove default path of config
    auto CommandLineParser::Parse(
        int argc,
        char **argv,
        std::ostream &output
    ) const -> std::optional<CommandLineOptions> {
        args::ArgumentParser parser("Krypton Server");
        parser.helpParams.addDefault = true;

        args::HelpFlag help(parser, "help", "Show this help message", {'h', "help"});
        args::ValueFlag<std::string> config(
            parser, "file", "Base YAML configuration",
            {'c', "config"}, "apps/server/configs/server.yml", args::Options::Single
        );
        args::ValueFlag<std::string> overlay(
            parser, "file", "YAML configuration with overrides",
            {'o', "overlay"}, args::Options::Single
        );

        try {
            parser.ParseCLI(argc, argv);
        } catch (const args::Help &) {
            output << parser;

            return std::nullopt;
        } catch (const args::Error &error) {
            throw std::invalid_argument(std::string(error.what()) + ". Run krypton_server --help for usage.");
        }

        CommandLineOptions options {
            .config_path = args::get(config),
            .overlay_path = std::nullopt
        };

        if (overlay) {
            options.overlay_path.emplace(args::get(overlay));
        }

        return options;
    }

} // namespace krypton::server
