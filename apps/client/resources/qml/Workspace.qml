pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: page
    required property var client
    spacing: 0

    Contacts { id: contacts; client: page.client }
    NewChat { id: newChat; client: page.client }

    Rectangle {
        Layout.preferredWidth: 262
        Layout.fillHeight: true
        color: palette.base

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            Label {
                text: "Krypton"
                color: palette.highlight
                font.bold: true
                font.pixelSize: 25
            }

            RowLayout {
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Чаты")
                    font.bold: true
                }
                PrimaryButton {
                    text: qsTr("+ Новый чат")
                    enabled: page.client.online && !page.client.busy && page.client.contacts.length > 0
                    onClicked: newChat.open()
                }
            }

            ListView {
                id: rooms
                Layout.fillHeight: true
                Layout.fillWidth: true
                clip: true
                spacing: 4
                model: page.client.chats
                ScrollBar.vertical: ScrollBar {}

                delegate: ItemDelegate {
                    id: row
                    required property var modelData
                    width: rooms.width
                    highlighted: page.client.room.id === modelData.id
                    onClicked: page.client.selectChat(modelData.id)

                    background: Rectangle {
                        radius: 10
                        color: row.highlighted ? "#28433f" : row.hovered ? palette.alternateBase : "transparent"
                    }
                    contentItem: Column {
                        spacing: 5
                        Label {
                            width: parent.width
                            text: row.modelData.peer
                            font.bold: true
                            elide: Text.ElideRight
                            color: row.modelData.ready ? palette.highlight : palette.text
                        }
                        Label {
                            width: parent.width
                            text: row.modelData.cipher
                            color: palette.placeholderText
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: rooms.count === 0
                    color: palette.placeholderText
                    text: qsTr("Чатов пока нет")
                }
            }

            Button {
                Layout.fillWidth: true
                text: page.client.invites.length ? qsTr("Контакты  ·  %1").arg(page.client.invites.length) : qsTr("Контакты")
                onClicked: contacts.open()
            }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: palette.mid }
            RowLayout {
                Rectangle {
                    implicitWidth: 9; implicitHeight: 9; radius: 5
                    color: page.client.online ? palette.highlight : "#efa886"
                }
                Label {
                    Layout.fillWidth: true
                    text: page.client.login
                    elide: Text.ElideRight
                }
                ToolButton {
                    text: qsTr("Выйти")
                    enabled: !page.client.busy
                    onClicked: page.client.logout()
                }
            }
            Button {
                Layout.fillWidth: true
                visible: !page.client.online
                enabled: !page.client.busy
                text: qsTr("Переподключиться")
                onClicked: page.client.reconnect()
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.margins: 20
        spacing: 12

        Conversation {
            Layout.fillWidth: true
            Layout.fillHeight: true
            client: page.client
        }
        Repeater {
            model: page.client.operations.length
            delegate: TransferProgress {
                required property int index
                Layout.fillWidth: true
                operation: page.client.operations[index] ?? {}
                onCancelled: page.client.cancel(operation.tag)
            }
        }
    }
}
