#ifndef KRYPTON_CLIENT_APPLICATION_H
#define KRYPTON_CLIENT_APPLICATION_H

#include <QGuiApplication>


namespace krypton::client {

    class Application {
    public:
        static auto Run(
            QGuiApplication &app
        ) -> int;
    };

} // namespace krypton::client

#endif //KRYPTON_CLIENT_APPLICATION_H
