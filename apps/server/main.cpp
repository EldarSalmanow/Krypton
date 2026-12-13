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
