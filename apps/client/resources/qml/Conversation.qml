import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: page

    required property var client
    readonly property bool connected: client.room.connected ?? false
    property string attachmentId: ""
    property string attachmentChat: ""

    FileDialog {
        id: openFile
        title: qsTr("Выбрать вложение")
        onAccepted: page.client.sendFile(selectedFile)
    }

    FileDialog {
        id: saveFile
        title: qsTr("Сохранить вложение")
        fileMode: FileDialog.SaveFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: {
            if (page.attachmentChat === page.client.selected)
                page.client.exportFile(page.attachmentId, selectedFile)
        }
    }

    Dialog {
        id: deleteRoom
        title: qsTr("Закрыть чат?")
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: page.client.deleteChat()
    }

    Label {
        anchors.centerIn: parent
        visible: !page.client.selected
        text: qsTr("Выбери чат или создай новый")
        color: "#b9c4d7"
        font.pixelSize: 17
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        visible: page.client.selected.length > 0
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3
                Label {
                    Layout.fillWidth: true
                    text: page.client.room.peer ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.pixelSize: 22
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    text: page.client.room.cipher ?? ""
                    elide: Text.ElideRight
                    color: "#b9c4d7"
                }
            }
            Button {
                visible: !page.connected
                enabled: page.client.online && !page.client.busy
                text: qsTr("Подключиться")
                onClicked: page.client.join()
            }
            Button {
                visible: page.connected
                enabled: !page.client.busy
                text: qsTr("Отключиться")
                onClicked: page.client.leave(false)
            }
            Button {
                visible: page.connected
                enabled: !page.client.busy
                text: qsTr("Отключить обоих")
                onClicked: page.client.leave(true)
            }
            ToolButton {
                enabled: !page.client.busy
                text: qsTr("Закрыть чат")
                onClicked: deleteRoom.open()
            }
        }

        Label {
            text: !page.client.online ? qsTr("Поток событий недоступен")
                 : !page.connected ? qsTr("Подключись к чату для отправки")
                 : page.client.ready ? qsTr("Сеансовый ключ согласован")
                 : qsTr("Ожидание собеседника и обмена ключами")
            color: page.client.ready ? "#a5efd9" : "#b9c4d7"
        }

        ListView {
            id: messages
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: page.client.messages
            ScrollBar.vertical: ScrollBar {}
            onCountChanged: Qt.callLater(positionViewAtEnd)

            delegate: Message {
                id: message
                required property var entry
                width: messages.width
                dataRow: message.entry
                onExportRequested: (id, name) => {
                    page.attachmentId = id
                    page.attachmentChat = page.client.selected
                    saveFile.selectedFile = saveFile.currentFolder + "/" + encodeURIComponent(name)
                    saveFile.open()
                }
            }
        }

        Repeater {
            model: [page.client.upload, page.client.download]
            delegate: RowLayout {
                id: transfer
                required property var modelData
                required property int index
                Layout.fillWidth: true
                visible: !!transfer.modelData.stage

                Label { text: transfer.modelData.stage ?? "" }
                ProgressBar {
                    Layout.fillWidth: true
                    value: transfer.modelData.value ?? 0
                }
                ToolButton {
                    text: qsTr("Отмена")
                    onClicked: transfer.index === 0 ? page.client.cancelUpload() : page.client.cancelDownload()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true

            Button {
                text: qsTr("Файл…")
                enabled: page.client.ready && !page.client.upload.stage
                onClicked: openFile.open()
            }
            TextField {
                id: input
                Layout.fillWidth: true
                placeholderText: qsTr("Сообщение")
                selectByMouse: true
                enabled: page.client.ready
                onAccepted: page.send()
            }
            Button {
                id: sendButton
                highlighted: true
                text: qsTr("Отправить")
                enabled: page.client.ready && !page.client.upload.stage && input.text.trim().length > 0
                onClicked: page.send()
            }
        }
    }

    Connections {
        target: page.client
        function onSelectionChanged() {
            input.clear()
        }
    }

    function send() {
        if (sendButton.enabled) {
            client.sendText(input.text)
            input.clear()
        }
    }
}
