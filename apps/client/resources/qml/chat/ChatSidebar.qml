pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Krypton.ViewModels
import "../components"
import "../dialogs"

Rectangle {
    id: page
    required property MainViewModel viewModel

    implicitWidth: 262
    color: palette.base

    ContactsDialog {
        id: contacts
        viewModel: page.viewModel.contacts
        available: page.viewModel.available
    }

    CreateChatDialog {
        id: newChat
        viewModel: page.viewModel.chat
        contacts: page.viewModel.contacts.items
        available: page.viewModel.available
    }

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
                enabled: page.viewModel.available && page.viewModel.contacts.items.length > 0
                onClicked: newChat.open()
            }
        }

        ListView {
            id: rooms
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            spacing: 4
            model: page.viewModel.chat.chats
            ScrollBar.vertical: ScrollBar {}

            delegate: ItemDelegate {
                id: row
                required property var modelData
                width: rooms.width
                highlighted: page.viewModel.chat.selectedChat.id === modelData.id
                onClicked: page.viewModel.chat.selectChat(modelData.id)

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
            readonly property int inviteCount: page.viewModel.contacts.invites.length
            text: inviteCount ? qsTr("Контакты  ·  %1").arg(inviteCount) : qsTr("Контакты")
            onClicked: contacts.open()
        }

        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: palette.mid }
        RowLayout {
            Rectangle {
                implicitWidth: 9; implicitHeight: 9; radius: 5
                color: page.viewModel.online ? palette.highlight : "#efa886"
            }
            Label {
                Layout.fillWidth: true
                text: page.viewModel.auth.currentLogin
                elide: Text.ElideRight
            }
            ToolButton {
                text: qsTr("Выйти")
                enabled: !page.viewModel.busy
                onClicked: page.viewModel.auth.logout()
            }
        }
        Button {
            Layout.fillWidth: true
            visible: !page.viewModel.online
            enabled: !page.viewModel.busy
            text: qsTr("Переподключиться")
            onClicked: page.viewModel.auth.reconnect()
        }
    }
}
