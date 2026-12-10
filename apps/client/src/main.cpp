#include <krypton/client/client.h>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setOrganizationName("Krypton");
    app.setApplicationName("Krypton Client");
    QQuickStyle::setStyle("Fusion");

    krypton::client::Client client;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"client", QVariant::fromValue(&client)}});
    engine.loadFromModule("Krypton.Client", "Window");
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return app.exec();
}
