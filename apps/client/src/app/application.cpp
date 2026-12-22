#include <krypton/client/app/application.h>

#include <krypton/client/ui/main_view_model.h>
#include <krypton/client/services/session_service.h>

#include "logging.h"

#include <QCommandLineParser>
#include <QFileInfo>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <boost/di.hpp>
#include <spdlog/spdlog.h>


namespace krypton::client {

    namespace {

        auto MakeInjector(
            const ApplicationConfig &config
        ) {
            namespace di = boost::di;

            return di::make_injector(
                di::bind<NetworkConfig>.to(config.network),
                di::bind<HistoryConfig>.to(config.history),
                di::bind<TransferConfig>.to(config.transfers)
            );
        }

    } // namespace

    auto Application::Run(
        QGuiApplication &app
    ) -> int {
        app.setOrganizationName("Krypton");
        app.setApplicationName("Krypton Client");
        QQuickStyle::setStyle("Fusion");

        QCommandLineParser parser;
        parser.addHelpOption();
        parser.addOption(QCommandLineOption("config", "Client configuration", "path"));
        parser.addOption(QCommandLineOption("overlay", "Configuration overrides", "path"));
        parser.process(app);

        auto config = LoadConfig(
            QFileInfo(parser.value("config")).filesystemFilePath(),
            QFileInfo(parser.value("overlay")).filesystemFilePath()
        );

        if (!config) {
            spdlog::critical("{}", config.error().message);

            return EXIT_FAILURE;
        }

        auto logging = InitializeLogging(config->logging);

        if (!logging) {
            spdlog::critical("{}", logging.error().message);

            return EXIT_FAILURE;
        }

        spdlog::info("Starting Krypton client");

        const auto injector = MakeInjector(*config);

        ui::MainViewModel view_model(
            injector.create<std::unique_ptr<services::SessionService>>(),
            QString::fromStdString(config->network.address)
        );

        QQmlApplicationEngine engine;
        engine.setInitialProperties({
            {"viewModel", QVariant::fromValue(&view_model)}
        });
        engine.loadFromModule("Krypton.Client", "MainWindow");

        if (engine.rootObjects().isEmpty()) {
            spdlog::critical("Cannot load the main window");

            return EXIT_FAILURE;
        }

        const auto status = app.exec();

        spdlog::info("Client event loop stopped");

        return status;
    }

} // namespace krypton::client
