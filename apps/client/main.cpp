#include <krypton/client/app/application.h>

#include <QQmlExtensionPlugin>
#include <spdlog/spdlog.h>


// TODO: remove or not?
Q_IMPORT_QML_PLUGIN(KryptonViewModelsPlugin)

int main(
    int argc,
    char **argv
) try {
    QGuiApplication app(argc, argv);

    return krypton::client::Application::Run(app);
} catch (const std::exception &error) {
    spdlog::critical("Krypton client failed: {}", error.what());

    return EXIT_FAILURE;
}
