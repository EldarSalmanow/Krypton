#ifndef KRYPTON_SERVER_APPLICATION_H
#define KRYPTON_SERVER_APPLICATION_H

#include <krypton/config/config.h>

#include <memory>


namespace grpc {

    class Server;
    class Service;

}

namespace krypton::server {

    class Application {
    public:
        explicit Application(
            config::ApplicationConfig config
        );

    public:
        ~Application();

    public:
        static auto Create(
            int argc,
            char **argv
        ) -> std::unique_ptr<Application>;

    public:
        auto Run() -> void;

    private:
        config::ApplicationConfig config_;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_APPLICATION_H
