find_package(Threads REQUIRED)

set(POSTGRES_SCHEMA_FILE "${CMAKE_CURRENT_SOURCE_DIR}/sql/postgres_schema.sql")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${POSTGRES_SCHEMA_FILE}")
file(READ "${POSTGRES_SCHEMA_FILE}" POSTGRES_SCHEMA_SQL)
configure_file(
        sql/postgres_schema.h.in
        generated/postgres_schema.h
        @ONLY
)

add_executable(krypton_server
        main.cpp
        src/server/application.cpp
        src/server/options.cpp
        src/config/config.cpp
        src/messaging/notifications.cpp
        src/messaging/broker.cpp
        src/repositories/chat_repository.cpp
        src/repositories/contact_repository.cpp
        src/repositories/repository.cpp
        src/repositories/user_repository.cpp
        src/rpc/auth_endpoint.cpp
        src/rpc/chat_endpoint.cpp
        src/rpc/contact_endpoint.cpp
        src/rpc/notification_endpoint.cpp
        src/rpc/transfer_endpoint.cpp
        src/rpc/middlewares.cpp
        src/services/auth_service.cpp
        src/services/chat_service.cpp
        src/services/contact_service.cpp
        src/services/notification_service.cpp
        src/services/transfer_service.cpp
        src/storage/postgres_storage.cpp
)

target_include_directories(krypton_server PRIVATE
        include
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_link_libraries(krypton_server PRIVATE
        Krypton::API
        Krypton::Core
        rabbitmq::rabbitmq-static
        taywee::args
        di::di
        libpqxx::pqxx
        spdlog::spdlog
        Threads::Threads
        yaml-cpp::yaml-cpp
)

if(WIN32)
    target_compile_definitions(krypton_server PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
