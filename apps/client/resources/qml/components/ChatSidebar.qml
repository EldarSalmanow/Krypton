import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: sidebar
    required property var backend
    signal createChatRequested()
    signal removeContactRequested(string contactId)

    color: Theme.panel
    radius: 14

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        TabBar {
            id: sidebarTabs
            Layout.fillWidth: true
            TabButton { text: "Чаты" }
            TabButton { text: "Контакты" }
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: sidebarTabs.currentIndex

            ColumnLayout {
                Button {
                    Layout.fillWidth: true
                    text: "Создать чат"
                    highlighted: true
                    enabled: sidebar.backend.contacts.length > 0 && !sidebar.backend.busy
                    onClicked: sidebar.createChatRequested()
                }
                Label {
                    visible: sidebar.backend.chats.length === 0
                    text: "Пока нет активных чатов"
                    Layout.alignment: Qt.AlignHCenter
                    color: Theme.mutedText
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: sidebar.backend.chats
                    delegate: ItemDelegate {
                        required property var modelData
                        width: ListView.view.width
                        text: modelData.peer
                        highlighted: modelData.id === sidebar.backend.chatId
                        onClicked: sidebar.backend.selectChat(modelData.id)
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
            }

            ColumnLayout {
                RowLayout {
                    Layout.fillWidth: true
                    TextField {
                        id: target
                        Layout.fillWidth: true
                        placeholderText: "Логин контакта"
                        onAccepted: if (add.enabled) add.clicked()
                    }
                    Button {
                        id: add
                        text: "Добавить"
                        enabled: target.text.trim().length > 0 && !sidebar.backend.busy
                        onClicked: {
                            sidebar.backend.requestContact(target.text)
                            target.clear()
                        }
                    }
                }
                Label {
                    text: "Входящие заявки"
                    visible: sidebar.backend.requests.length > 0
                    font.bold: true
                }
                ListView {
                    visible: count > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(contentHeight, 188)
                    clip: true
                    model: sidebar.backend.requests
                    delegate: ColumnLayout {
                        id: requestRow
                        required property var modelData
                        width: ListView.view.width
                        Label { text: requestRow.modelData.login }
                        RowLayout {
                            Button {
                                text: "Принять"
                                enabled: !sidebar.backend.busy
                                onClicked: sidebar.backend.respond(requestRow.modelData.id, true)
                            }
                            Button {
                                text: "Отклонить"
                                enabled: !sidebar.backend.busy
                                onClicked: sidebar.backend.respond(requestRow.modelData.id, false)
                            }
                        }
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
                Label {
                    visible: sidebar.backend.contacts.length === 0
                    text: "Список контактов пуст"
                    color: Theme.mutedText
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: sidebar.backend.contacts
                    delegate: RowLayout {
                        id: contactRow
                        required property var modelData
                        width: ListView.view.width
                        Label {
                            text: contactRow.modelData.login
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        ToolButton {
                            text: "Удалить"
                            enabled: !sidebar.backend.busy
                            onClicked: sidebar.removeContactRequested(contactRow.modelData.id)
                        }
                    }
                    ScrollBar.vertical: ScrollBar {}
                }
            }
        }
    }
}
