find_package(Qt6 6.5 REQUIRED
        COMPONENTS Concurrent Qml Quick QuickControls2 QuickDialogs2 Sql
)
qt_standard_project_setup(REQUIRES 6.5 SUPPORTS_UP_TO 6.8)

add_library(krypton_client_lib STATIC
        include/krypton/client/network/grpc_client.h
        include/krypton/client/services/chat_service.h
        include/krypton/client/services/contact_service.h
        include/krypton/client/services/session_service.h
        include/krypton/client/services/transfer_service.h

        src/app/config.cpp
        src/domain/chat.cpp
        src/domain/key_exchange.cpp
        src/domain/message.cpp
        src/domain/message_cipher.cpp
        src/network/grpc_client.cpp
        src/repositories/message_repository.cpp
        src/services/auth_service.cpp
        src/services/chat_service.cpp
        src/services/contact_service.cpp
        src/services/session_service.cpp
        src/services/transfer_service.cpp
        src/ui/auth_view_model.cpp
        src/ui/chat_view_model.cpp
        src/ui/contacts_view_model.cpp
        src/ui/main_view_model.cpp
        src/ui/message_list_model.cpp
        src/ui/session_worker.cpp
        src/ui/transfer_view_model.cpp
)

qt_add_qml_module(krypton_client_lib
        URI Krypton.ViewModels
        CLASS_NAME KryptonViewModelsPlugin
        OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Krypton/ViewModels"
        SOURCES
        include/krypton/client/ui/auth_view_model.h
        include/krypton/client/ui/chat_view_model.h
        include/krypton/client/ui/contacts_view_model.h
        include/krypton/client/ui/main_view_model.h
        include/krypton/client/ui/message_list_model.h
        include/krypton/client/ui/session_worker.h
        include/krypton/client/ui/transfer_view_model.h
)

if(MSVC)
    target_compile_options(krypton_client_lib PUBLIC /utf-8)
endif()

target_compile_definitions(krypton_client_lib PUBLIC QT_NO_KEYWORDS)

target_include_directories(krypton_client_lib
        PUBLIC include
        PRIVATE include/krypton/client/ui
)

target_link_libraries(krypton_client_lib
        PUBLIC
        Krypton::API
        Krypton::Core
        Qt6::Qml
        Qt6::Gui
        Qt6::Sql
        tl::expected

        PRIVATE
        Qt6::Concurrent
        spdlog::spdlog
        yaml-cpp::yaml-cpp
)

qt_add_executable(krypton_client
        src/app/application.cpp
        src/app/logging.cpp
        main.cpp
)

target_link_libraries(krypton_client PRIVATE
        krypton_client_lib
        krypton_client_libplugin
        Qt6::Quick
        Qt6::QuickControls2
        Qt6::QuickDialogs2
        di::di
        spdlog::spdlog
)

qt_add_qml_module(krypton_client
        URI Krypton.Client
        IMPORT_PATH "${CMAKE_CURRENT_BINARY_DIR}"
        QML_FILES
        resources/qml/MainWindow.qml
        resources/qml/chat/ChatSidebar.qml
        resources/qml/chat/ChatView.qml
        resources/qml/chat/MessageBubble.qml
        resources/qml/chat/MessageInput.qml
        resources/qml/components/PrimaryButton.qml
        resources/qml/components/TransferItem.qml
        resources/qml/dialogs/ContactsDialog.qml
        resources/qml/dialogs/CreateChatDialog.qml
        resources/qml/pages/AuthPage.qml
        resources/qml/pages/MessengerPage.qml
)
