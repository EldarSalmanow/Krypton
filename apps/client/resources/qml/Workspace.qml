import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    required property var client

    Contacts {
        id: contacts
        client: page.client
        anchors.centerIn: parent
    }

    NewChat {
        id: newChat
        client: page.client
        anchors.centerIn: parent
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            color: "#1b2230"
            Layout.fillWidth: true
            implicitHeight: 60

            RowLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 12

                Label {
                    text: "Krypton"
                    font.pixelSize: 21
                    font.bold: true
                    color: "#a5efd9"
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: page.client.login
                    textFormat: Text.PlainText
                    font.bold: true
                }
                Label {
                    text: page.client.online ? qsTr("В сети") : qsTr("Нет потока событий")
                    color: page.client.online ? "#a5efd9" : "#f0af9e"
                }
                Button {
                    visible: !page.client.online
                    text: qsTr("Переподключить")
                    onClicked: page.client.reconnect()
                }
                Button {
                    text: qsTr("Выйти")
                    onClicked: page.client.logout()
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                color: "#171e2a"
                Layout.preferredWidth: 262
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 14
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Чаты")
                            font.pixelSize: 20
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        Button {
                            text: qsTr("Новый")
                            highlighted: true
                            enabled: !page.client.busy && page.client.contacts.length > 0
                            onClicked: newChat.open()
                        }
                    }

                    ListView {
                        id: chats
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        clip: true
                        spacing: 4
                        model: page.client.chats
                        ScrollBar.vertical: ScrollBar {}

                        delegate: ItemDelegate {
                            id: chatRow
                            required property var modelData
                            width: chats.width
                            highlighted: page.client.selected === chatRow.modelData.id
                            onClicked: page.client.selectChat(chatRow.modelData.id)

                            contentItem: Column {
                                spacing: 4
                                Label {
                                    width: parent.width
                                    text: chatRow.modelData.peer
                                    color: chatRow.highlighted ? "#142720" : "#edf1f8"
                                    textFormat: Text.PlainText
                                    font.bold: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    width: parent.width
                                    text: chatRow.modelData.cipher
                                    font.pixelSize: 11
                                    color: chatRow.highlighted ? "#234438" : "#b9c4d7"
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            visible: chats.count === 0
                            text: qsTr("Чатов пока нет")
                            color: "#b9c4d7"
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        text: page.client.invites.length
                              ? qsTr("Контакты · %1 заявки").arg(page.client.invites.length)
                              : qsTr("Контакты")
                        onClicked: contacts.open()
                    }
                }
            }

            Rectangle { color: "#283347"; Layout.preferredWidth: 1; Layout.fillHeight: true }

            Conversation {
                Layout.fillWidth: true
                Layout.fillHeight: true
                client: page.client
            }
        }
    }
}
