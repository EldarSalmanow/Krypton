pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Krypton.ViewModels
import "../components"

Item {
    id: page
    required property ChatViewModel viewModel
    required property bool available
    required property bool online
    required property bool sending
    required property bool hasContacts

    readonly property var room: viewModel.selectedChat
    readonly property string chatId: room.id ?? ""

    FileDialog {
        id: saveFile
        property string chat
        property var row
        title: qsTr("Сохранить файл")
        fileMode: FileDialog.SaveFile
        currentFolder: StandardPaths.writableLocation(StandardPaths.DownloadLocation)
        onAccepted: {
            if (chat === page.chatId)
                page.viewModel.saveAttachment(row, selectedFile)
        }
    }

    Dialog {
        id: confirm
        modal: true
        anchors.centerIn: parent
        title: qsTr("Закрыть чат для обоих участников?")
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: page.viewModel.deleteChat()
    }

    Label {
        anchors.centerIn: parent
        visible: !page.chatId
        color: palette.placeholderText
        text: page.hasContacts ? qsTr("Выберите чат или создайте новый")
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
                onClicked: page.viewModel.joinChat()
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
                        onTriggered: page.viewModel.leaveChat(false)
                    }
                    MenuItem {
                        text: qsTr("Отключить обоих")
                        enabled: !!page.room.connected
                        onTriggered: page.viewModel.leaveChat(true)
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
            text: !page.online ? qsTr("Соединение с сервером потеряно")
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
            model: page.viewModel.messages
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
                height: page.viewModel.messages.hasMore ? 42 : 0
                ToolButton {
                    anchors.centerIn: parent
                    visible: page.viewModel.messages.hasMore
                    enabled: !page.viewModel.messages.loading
                    text: qsTr("Загрузить предыдущие")
                    onClicked: {
                        messages.followLatest = false
                        page.viewModel.messages.loadMore()
                    }
                }
            }
            delegate: MessageBubble {
                width: messages.width
                onExportRequested: (row, name) => {
                    saveFile.chat = page.chatId
                    saveFile.row = row
                    saveFile.selectedFile = saveFile.currentFolder + "/" + encodeURIComponent(name)
                    saveFile.open()
                }
            }
            Label {
                anchors.centerIn: parent
                visible: !messages.count && !page.viewModel.messages.loading
                text: qsTr("Сообщений пока нет")
                color: palette.placeholderText
            }
            Connections {
                target: page.viewModel.messages
                function onScrollToEnd() {
                    messages.followLatest = true
                    Qt.callLater(messages.positionViewAtEnd)
                }
            }
        }

        MessageInput {
            viewModel: page.viewModel
            available: page.available && !page.sending
            Layout.fillWidth: true
        }
    }
}
