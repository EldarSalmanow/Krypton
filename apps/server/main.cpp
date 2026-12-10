/*
 *
 * config/config.h (PASS) + config.cpp
 *
 * events/events.h + events.cpp
 * events/message_broker.h + message_broker.cpp
 *
 * repositories/chat_repository.h (PASS) + chat_repository.cpp (PASS)
 * repositories/contact_repository.h (PASS) + contact_repository.cpp (PASS)
 * repositories/models.h (PASS)
 * repositories/repository.h (PASS)
 * repositories/user_repository.h (PASS) + user_repository.cpp (PASS)
 *
 * rpc/auth_endpoint.h (PASS) + auth_endpoint.cpp (PASS)
 * rpc/chat_endpoint.h (PASS) + chat_endpoint.cpp (PASS)
 * rpc/contact_endpoint.h (PASS) + contact_endpoint.cpp (PASS)
 * rpc/middlewares.h + middlewares.cpp
 *
 * server/application.h (PASS) + application.cpp (PASS)
 * server/error.h
 * server/options.h (PASS) + options.cpp (PASS)
 *
 * services/auth_service.h + auth_service.cpp
 * services/chat_service.h + chat_service.cpp
 * services/contact_service.h + contact_service.cpp
 *
 * storage/postgres_storage.h (PASS) + postgres_storage.cpp (PASS)
 * storage/storage.h (PASS)
 *
 */

#include <krypton/server/application.h>

#include <spdlog/spdlog.h>


int main(
    int argc,
    char **argv
) try {
    if (const auto application = krypton::server::Application::Create(argc, argv)) {
        application->Run();
    }

    return EXIT_SUCCESS;
} catch (const std::exception &error) {
    spdlog::critical("Krypton server failed: {}", error.what());

    return EXIT_FAILURE;
}
