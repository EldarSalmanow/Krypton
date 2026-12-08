/*
 *
 * config/config.h (PASS) + config.cpp
 *
 * events/events.h + events.cpp
 * events/message_broker.h + message_broker.cpp
 *
 * repositories/chat_repository.h + chat_repository.cpp
 * repositories/contact_repository.h + contact_repository.cpp
 * repositories/repository.h
 * repositories/user_repository.h + user_repository.cpp
 *
 * rpc/auth_endpoint.h (PASS) + auth_endpoint.cpp (PASS)
 * rpc/chat_endpoint.h (PASS) + chat_endpoint.cpp (PASS)
 * rpc/contact_endpoint.h (PASS) + contact_endpoint.cpp (PASS)
 * rpc/middlewares.h + middlewares.cpp
 *
 * server/application.h (PASS) + application.cpp (PASS)
 * server/error.h
 * server/models.h
 * server/options.h (PASS) + options.cpp (PASS)
 * server/validation.h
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
