import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts

Rectangle {
    id: conversation
    required property var backend
    readonly property var room: backend.room

    color: "#151f2d"
    radius: 14
    Label {
        anchors.centerIn: parent
        visible: !conversation.backend.chatId
        text: "Откройте чат из списка"
        font.pixelSize: 22
        color: Theme.mutedText
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        visible: conversation.backend.chatId.length > 0
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: conversation.room.peer ?? ""
                    font.pixelSize: 24
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    color: Theme.mutedText
                    text: conversation.backend.ready ? "Ключ согласован" :
                          conversation.room.connected ? "Ожидание обмена ключами" : "Отключён"
                }
            }
            Button {
                text: conversation.room.connected ? "Отключиться" : "Подключиться"
                enabled: !conversation.backend.busy
                onClicked: conversation.backend.setConnected(!conversation.room.connected)
            }
            ToolButton {
                text: "Действия"
                onClicked: chatMenu.open()
                Menu {
                    id: chatMenu
                    MenuItem {
                        text: "Отключить обоих"
                        enabled: conversation.room.connected && !conversation.backend.busy
                        onTriggered: conversation.backend.disconnectBoth()
                    }
                    MenuItem {
                        text: "Закрыть чат"
                        enabled: !conversation.backend.busy
                        onTriggered: closeDialog.open()
                    }
                }
            }
        }

        ListView {
            id: history
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10
            clip: true
            model: conversation.backend.messages
            onCountChanged: positionViewAtEnd()
            ScrollBar.vertical: ScrollBar {}
            delegate: MessageBubble {
                required property var item
                width: ListView.view.width
                message: item
                onSaveRequested: messageId => {
                    saveDialog.messageId = messageId
                    saveDialog.selectedFile = ""
                    saveDialog.open()
                }
            }
        }

        TransferProgressBanner {
            Layout.fillWidth: true
            backend: conversation.backend
        }

        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: composer
                Layout.fillWidth: true
                placeholderText: "Сообщение"
                onAccepted: if (send.enabled) send.clicked()
                Connections {
                    target: conversation.backend
                    function onChatChanged() {
                        if (composer.chat !== conversation.backend.chatId) {
                            composer.clear()
                            composer.chat = conversation.backend.chatId
                        }
                    }
                }
                property string chat: ""
            }
            Button {
                text: "Файл"
                enabled: conversation.backend.ready && !conversation.backend.upload.stage
                onClicked: fileDialog.open()
            }
            Button {
                id: send
                text: "Отправить"
                highlighted: true
                enabled: conversation.backend.ready && !conversation.backend.upload.stage && composer.text.trim().length > 0
                onClicked: {
                    conversation.backend.sendText(composer.text)
                    composer.clear()
                }
            }
        }
    }

    Dialog {
        id: closeDialog
        anchors.centerIn: Overlay.overlay
        title: "Закрыть этот чат?"
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: conversation.backend.closeChat()
    }

    Dialogs.FileDialog {
        id: fileDialog
        title: "Выбрать вложение"
        onAccepted: conversation.backend.sendFile(selectedFile)
    }
    Dialogs.FileDialog {
        id: saveDialog
        property string messageId
        title: "Сохранить вложение"
        fileMode: Dialogs.FileDialog.SaveFile
        onAccepted: conversation.backend.exportFile(messageId, selectedFile)
    }
}
