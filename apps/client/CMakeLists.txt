cmake_minimum_required(VERSION 3.22)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(KryptonClient LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    find_package(Boost REQUIRED CONFIG)
    find_package(libsodium REQUIRED)
    find_package(gRPC REQUIRED)
    find_package(Protobuf REQUIRED)

    add_subdirectory(../../libs/core core)
    add_subdirectory(../../libs/api api)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql)
qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(krypton_client
        include/krypton/client/client.h
        include/krypton/client/transfers.h
        src/main.cpp
        src/client.cpp
        src/gateway.cpp
        src/storage.cpp
        src/codec.cpp
        src/keyring.cpp
        src/transfers.cpp
)

set(QML_FILES
        resources/qml/Window.qml
        resources/qml/Login.qml
        resources/qml/Workspace.qml
        resources/qml/Conversation.qml
        resources/qml/Message.qml
        resources/qml/Contacts.qml
        resources/qml/NewChat.qml
)

foreach(FILE IN LISTS QML_FILES)
    get_filename_component(NAME "${FILE}" NAME)
    set_source_files_properties("${FILE}" PROPERTIES QT_RESOURCE_ALIAS "${NAME}")
endforeach()

qt_add_qml_module(krypton_client
        URI Krypton.Client
        QML_FILES ${QML_FILES}
)

target_include_directories(krypton_client PRIVATE include)
target_link_libraries(krypton_client PRIVATE
        Krypton::API
        Krypton::Core
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::Sql
)

if(MSVC)
    target_compile_options(krypton_client PRIVATE /utf-8)
    target_compile_definitions(krypton_client PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
