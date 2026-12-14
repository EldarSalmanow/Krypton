pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Item {
    id: page
    required property var client
    readonly property var room: client.room
    readonly property string chatId: room.id ?? ""
    readonly property bool available: client.online && !client.busy
    readonly property bool canSend: available && !!room.ready && !client.sending

    onChatIdChanged: input.clear()

    function send() {
        if (sendButton.enabled) {
            client.sendText(input.text)
            input.clear()
        }
    }

    FileDialog {
        id: openFile
        property string chat
        title: qsTr("Выберите файл")
        onAccepted: {
            if (chat === page.chatId && page.canSend)
                page.client.sendFile(selectedFile)
        }
    }

    FileDialog {
        id: saveFile
        property string chat
        property var row
        title: qsTr("Сохранить файл")
        fileMode: FileDialog.SaveFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: {
            if (chat === page.chatId)
                page.client.exportFile(row, selectedFile)
        }
    }

    Dialog {
        id: confirm
        modal: true
        anchors.centerIn: parent
        title: qsTr("Закрыть чат для обоих участников?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: page.client.deleteChat()
    }

    Label {
        anchors.centerIn: parent
        visible: !page.chatId
        color: palette.placeholderText
        text: page.client.contacts.length ? qsTr("Выберите чат или создайте новый")
                                         : qsTr("Откройте контакты и пригласите собеседника")
    }

    ColumnLayout {
        anchors.fill: parent
        visible: !!page.chatId
        spacing: 12

        RowLayout {
            ColumnLayout {
                Layout.fillWidth: true
                Label {
                    Layout.fillWidth: true
                    font.pixelSize: 22
                    font.bold: true
                    elide: Text.ElideRight
                    text: page.room.peer ?? ""
                }
                Label {
                    color: palette.placeholderText
                    text: page.room.cipher ?? ""
                }
            }

            PrimaryButton {
                visible: !page.room.connected
                text: qsTr("Подключиться")
                enabled: page.available
                onClicked: page.client.join()
            }
            ToolButton {
                text: qsTr("Действия…")
                enabled: page.available
                onClicked: actions.open()

                Menu {
                    id: actions
                    y: parent.height
                    x: parent.width - width
                    MenuItem {
                        text: qsTr("Отключиться")
                        enabled: !!page.room.connected
                        onTriggered: page.client.leave(false)
                    }
                    MenuItem {
                        text: qsTr("Отключить обоих")
                        enabled: !!page.room.connected
                        onTriggered: page.client.leave(true)
                    }
                    MenuSeparator {}
                    MenuItem { text: qsTr("Закрыть чат"); onTriggered: confirm.open() }
                }
            }
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: page.room.ready ? palette.highlight : palette.placeholderText
            text: !page.client.online ? qsTr("Соединение с сервером потеряно")
                : !page.room.connected ? qsTr("Подключитесь к чату для отправки")
                : page.room.ready ? qsTr("Сеансовый ключ согласован")
                : qsTr("Ожидание собеседника и обмена ключами")
        }

        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: palette.mid }

        ListView {
            id: messages
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: page.client.messages
            property bool followLatest: true

            onMovementStarted: followLatest = false
            onMovementEnded: followLatest = atYEnd
            onContentHeightChanged: {
                if (followLatest)
                    Qt.callLater(messages.positionViewAtEnd)
            }

            ScrollBar.vertical: ScrollBar {}

            header: Item {
                width: messages.width
                height: page.client.hasMore ? 42 : 0
                ToolButton {
                    anchors.centerIn: parent
                    visible: page.client.hasMore
                    enabled: !page.client.loading
                    text: qsTr("Загрузить предыдущие")
                    onClicked: {
                        messages.followLatest = false
                        page.client.loadMore()
                    }
                }
            }
            delegate: Message {
                required property var entry
                width: messages.width
                dataRow: entry
                onExportRequested: (row, name) => {
                    saveFile.chat = page.chatId
                    saveFile.row = row
                    saveFile.selectedFile = saveFile.currentFolder + "/" + encodeURIComponent(name)
                    saveFile.open()
                }
            }
            Label {
                anchors.centerIn: parent
                visible: !messages.count && !page.client.loading
                text: qsTr("Сообщений пока нет")
                color: palette.placeholderText
            }
            Connections {
                target: page.client
                function onScrollToEnd() {
                    messages.followLatest = true
                    Qt.callLater(messages.positionViewAtEnd)
                }
            }
        }

        RowLayout {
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
    }
}
