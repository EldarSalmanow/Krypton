add_executable(krypton_tests
        libs/api/cipher_transfer_test.cpp
        libs/core/cipher_context_test.cpp
        libs/core/hash_test.cpp
        libs/core/key_exchange_test.cpp
        libs/core/mac_guffin_algorithm_test.cpp
        libs/core/rc6_algorithm_test.cpp
)

target_link_libraries(krypton_tests PRIVATE
        Krypton::API
        Krypton::Core

        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(krypton_tests)

add_executable(krypton_server_tests
        apps/server/notification_service_test.cpp
        apps/server/transfer_service_test.cpp
        ../apps/server/src/messaging/broker.cpp
        ../apps/server/src/messaging/notifications.cpp
        ../apps/server/src/repositories/repository.cpp
        ../apps/server/src/repositories/chat_repository.cpp
        ../apps/server/src/services/chat_service.cpp
        ../apps/server/src/services/notification_service.cpp
        ../apps/server/src/services/transfer_service.cpp
)

target_include_directories(krypton_server_tests PRIVATE ../apps/server/include)

target_link_libraries(krypton_server_tests PRIVATE
        Krypton::API
        libpqxx::pqxx
        rabbitmq::rabbitmq-static
        spdlog::spdlog
        GTest::gtest_main
)

if(WIN32)
    target_compile_definitions(krypton_server_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

gtest_discover_tests(krypton_server_tests)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 Sql)

add_executable(krypton_client_tests apps/client/client_test.cpp)
target_link_libraries(krypton_client_tests PRIVATE
        krypton_client_lib
        Qt6::Quick
        Qt6::QuickControls2
        GTest::gtest
)

add_test(NAME ClientTests COMMAND krypton_client_tests)
set_tests_properties(ClientTests PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/apps/client/resources/qml"
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
)
