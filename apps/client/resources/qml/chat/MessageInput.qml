pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Krypton.ViewModels
import "../components"

RowLayout {
    id: page
    required property ChatViewModel viewModel
    required property bool available

    readonly property var room: viewModel.selectedChat
    readonly property string chatId: room.id ?? ""
    readonly property bool canSend: available && !!room.ready

    onChatIdChanged: input.clear()

    Connections {
        target: page.viewModel
        function onTextAccepted(chat, text) {
            if (chat === page.chatId && input.text === text)
                input.clear()
        }
    }

    function send() {
        if (sendButton.enabled)
            viewModel.sendText(input.text)
    }

    FileDialog {
        id: openFile
        property string chat
        title: qsTr("Выберите файл")
        onAccepted: {
            if (chat === page.chatId && page.canSend)
                page.viewModel.sendFile(selectedFile)
        }
    }

    Button {
        verticalPadding: 8
        text: qsTr("Файл…")
        enabled: page.canSend
        onClicked: {
            openFile.chat = page.chatId
            openFile.open()
        }
    }
    TextField {
        padding: 8
        id: input
        Layout.fillWidth: true
        placeholderText: qsTr("Сообщение")
        enabled: !!page.room.ready
        onAccepted: page.send()
    }
    PrimaryButton {
        id: sendButton
        text: qsTr("Отправить")
        enabled: page.canSend && input.text.trim().length > 0
        onClicked: page.send()
    }
}
