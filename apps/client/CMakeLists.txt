find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql)
qt_standard_project_setup(REQUIRES 6.5 SUPPORTS_UP_TO 6.8)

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

qt_add_qml_module(krypton_client
        URI Krypton.Client
        QML_FILES
            resources/qml/Window.qml
            resources/qml/Login.qml
            resources/qml/Workspace.qml
            resources/qml/Conversation.qml
            resources/qml/Message.qml
            resources/qml/Contacts.qml
            resources/qml/NewChat.qml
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
