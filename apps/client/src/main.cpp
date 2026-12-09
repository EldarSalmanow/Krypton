#include <krypton/client/client_controller.h>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include <cstdlib>

int main(
    int argc,
    char **argv
) try {
    QGuiApplication application(argc, argv);
    application.setOrganizationName("Krypton");
    application.setApplicationName("Krypton");
    QQuickStyle::setStyle("Material");

    krypton::client::ClientController client;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"backend", QVariant::fromValue(&client)}});
    engine.loadFromModule("Krypton.Client", "ClientWindow");
    return engine.rootObjects().isEmpty() ? EXIT_FAILURE : application.exec();
} catch (const std::exception &error) {
    qCritical("%s", error.what());
    return EXIT_FAILURE;
}
