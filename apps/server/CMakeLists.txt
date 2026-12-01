find_package(OpenSSL 3.2 REQUIRED COMPONENTS Crypto)
find_package(Threads REQUIRED)

set(POSTGRES_SCHEMA_FILE "${CMAKE_CURRENT_SOURCE_DIR}/sql/postgres_schema.sql")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${POSTGRES_SCHEMA_FILE}")
file(READ "${POSTGRES_SCHEMA_FILE}" POSTGRES_SCHEMA_SQL)
configure_file(
        src/repositories/postgres_schema.h.in
        generated/postgres_schema.h
        @ONLY
)

add_executable(krypton_server
        main.cpp
        src/broker/rabbit_broker.cpp
        src/config/command_line.cpp
        src/config/config.cpp
        src/repositories/postgres_store.cpp
        src/rpc/endpoints.cpp
        src/rpc/server.cpp
        src/security/security.cpp
        src/services/auth_service.cpp
        src/services/chat_service.cpp
        src/services/contact_service.cpp
        src/services/event_hub.cpp
)

target_include_directories(krypton_server PRIVATE
        include
        "${CMAKE_CURRENT_BINARY_DIR}/generated"
)

target_link_libraries(krypton_server PRIVATE
        Krypton::API
        Krypton::Core
        amqpcpp
        taywee::args
        Boost::headers
        di::di
        libpqxx::pqxx
        OpenSSL::Crypto
        spdlog::spdlog
        Threads::Threads
        yaml-cpp::yaml-cpp
)

if(WIN32)
    target_compile_definitions(krypton_server PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(krypton_server PRIVATE ws2_32 mswsock)
endif()
