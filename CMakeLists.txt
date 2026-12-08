cmake_minimum_required(VERSION 3.22)

project(Krypton
        VERSION 1.0.0
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

#if(MSVC)
#    add_compile_options(/W4 /WX)
#else()
#    add_compile_options(-Wall -Wextra -Werror -Wpedantic)
#endif()

find_package(args REQUIRED)
find_package(Boost REQUIRED CONFIG)
find_package(di REQUIRED)
find_package(gRPC REQUIRED)
find_package(GTest REQUIRED)
find_package(libpqxx REQUIRED)
find_package(libsodium REQUIRED)
find_package(Protobuf REQUIRED)
find_package(rabbitmq-c REQUIRED CONFIG)
find_package(spdlog REQUIRED)
find_package(yaml-cpp REQUIRED)

add_subdirectory(libs/core)
add_subdirectory(libs/api)
add_subdirectory(apps/server)

option(KRYPTON_BUILD_CLIENT "Build the Qt client" ON)
if(KRYPTON_BUILD_CLIENT)
    add_subdirectory(apps/client)
endif()

enable_testing()
add_subdirectory(tests)
