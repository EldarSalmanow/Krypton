#include <krypton/server/application.h>

#include <spdlog/spdlog.h>

#include <cstdlib>
#include <exception>


int main(
    int argc,
    char **argv
) try {
    const auto application = krypton::server::Application::Create(argc, argv);

    if (application) {
        application->Run();
    }

    return EXIT_SUCCESS;
} catch (const std::exception &error) {
    spdlog::critical("Krypton server failed: {}", error.what());

    return EXIT_FAILURE;
}
