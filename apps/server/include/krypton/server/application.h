#ifndef KRYPTON_SERVER_APPLICATION_H
#define KRYPTON_SERVER_APPLICATION_H

#include <memory>
#include <vector>


namespace grpc {
    class Server;
    class Service;
}

namespace krypton::server {

    class Application {
    public:
        static auto Create(
            int argc,
            char **argv
        ) -> std::unique_ptr<Application>;

        ~Application();

        auto Run() -> void;

    private:
        Application();

        std::vector<std::unique_ptr<grpc::Service>> services_;
        std::unique_ptr<grpc::Server> server_;
    };

} // namespace krypton::server

#endif //KRYPTON_SERVER_APPLICATION_H
