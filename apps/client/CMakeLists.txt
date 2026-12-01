# TODO: check building with Qt
#find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick Sql)

#set(CMAKE_AUTOMOC ON)
#set(CMAKE_AUTORCC ON)
#set(CMAKE_AUTOUIC ON)

#qt_add_resources(CLIENT_RESOURCES
#        resources/qml/main.qml
#)

# TODO: add real client sources
add_executable(krypton_client WIN32 MACOSX_BUNDLE
        main.cpp
#        ${CLIENT_RESOURCES}
)

target_include_directories(krypton_client PRIVATE
        include
)

target_link_libraries(krypton_client PRIVATE
        Krypton::API
        Krypton::Core

#        Qt6::Core
#        Qt6::Gui
#        Qt6::Qml
#        Qt6::Quick
#        Qt6::Sql
        spdlog::spdlog
)
