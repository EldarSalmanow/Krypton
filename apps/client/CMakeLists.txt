find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 QuickDialogs2 Sql)

set(CMAKE_AUTOMOC ON)

qt_add_executable(krypton_client WIN32 MACOSX_BUNDLE
        include/krypton/client/client_controller.h
        include/krypton/client/transfers/transfer_manager.h
        src/main.cpp
        src/client_controller.cpp
        src/network/grpc_gateway.cpp
        src/sessions/key_exchange_manager.cpp
        src/storage/history_store.cpp
        src/transfers/media.cpp
        src/transfers/transfer_manager.cpp
)

set(CLIENT_QML_FILES
        resources/qml/ClientWindow.qml
        resources/qml/Theme.qml
        resources/qml/pages/AuthenticationPage.qml
        resources/qml/pages/ChatWorkspace.qml
        resources/qml/components/ChatSidebar.qml
        resources/qml/components/ConversationPane.qml
        resources/qml/components/MessageBubble.qml
        resources/qml/components/TransferProgressBanner.qml
        resources/qml/dialogs/CreateChatDialog.qml
        resources/qml/dialogs/ContactsDialog.qml
)

set_source_files_properties(resources/qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

foreach(QML_FILE IN LISTS CLIENT_QML_FILES)
    get_filename_component(QML_NAME "${QML_FILE}" NAME)
    set_source_files_properties("${QML_FILE}" PROPERTIES QT_RESOURCE_ALIAS "${QML_NAME}")
endforeach()

qt_add_qml_module(krypton_client
        URI Krypton.Client
        RESOURCE_PREFIX /qt/qml
        QML_FILES ${CLIENT_QML_FILES}
)

target_include_directories(krypton_client PRIVATE
        include
)

target_link_libraries(krypton_client PRIVATE
        Krypton::API
        Krypton::Core

        Qt6::Core
        Qt6::Gui
        Qt6::Qml
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        Qt6::Sql
)

if(MSVC)
    target_compile_options(krypton_client PRIVATE /utf-8)
endif()
