find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2 QuickDialogs2 Sql)
qt_standard_project_setup(REQUIRES 6.5 SUPPORTS_UP_TO 6.8)

add_library(krypton_client_lib STATIC
        include/krypton/client/client.h
        include/krypton/client/gateway.h
        include/krypton/client/session.h
        include/krypton/client/transfers.h
        src/client.cpp
        src/session.cpp
        src/gateway.cpp
        src/transfers.cpp
        src/history.cpp
        src/crypto.cpp
        src/key_exchange.cpp
        src/files.cpp
)

target_include_directories(krypton_client_lib PUBLIC include)
target_compile_definitions(krypton_client_lib PUBLIC QT_NO_KEYWORDS)
target_link_libraries(krypton_client_lib PUBLIC
        Krypton::API
        Krypton::Core
        Qt6::Gui
        Qt6::Sql
)

if(MSVC)
    target_compile_options(krypton_client_lib PUBLIC /utf-8)
endif()

qt_add_executable(krypton_client src/main.cpp)

qt_add_qml_module(krypton_client
        URI Krypton.Client
        QML_FILES
            resources/qml/Window.qml
            resources/qml/Login.qml
            resources/qml/PrimaryButton.qml
            resources/qml/Workspace.qml
            resources/qml/Conversation.qml
            resources/qml/Message.qml
            resources/qml/Contacts.qml
            resources/qml/NewChat.qml
            resources/qml/TransferProgress.qml
)

target_link_libraries(krypton_client PRIVATE
        krypton_client_lib
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
)
