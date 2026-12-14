pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    required property var client
    readonly property bool available: client.online && !client.busy

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 500
    height: Math.min(530, parent.height - 48)
    modal: true
    title: qsTr("Контакты")
    standardButtons: Dialog.Close

    function invite() {
        if (add.enabled) {
            client.invite(login.text)
            login.clear()
        }
    }

    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            TextField {
                padding: 8
                id: login
                Layout.fillWidth: true
                placeholderText: qsTr("Логин пользователя")
                onAccepted: dialog.invite()
            }
            PrimaryButton {
                id: add
                text: qsTr("Пригласить")
                enabled: dialog.available && login.text.trim().length > 0
                onClicked: dialog.invite()
            }
        }

        TabBar {
            id: tabs
            Layout.fillWidth: true
            TabButton { text: qsTr("Контакты (%1)").arg(dialog.client.contacts.length) }
            TabButton { text: qsTr("Заявки (%1)").arg(dialog.client.invites.length) }
        }

        ListView {
            id: people
            readonly property bool requests: tabs.currentIndex === 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: requests ? dialog.client.invites : dialog.client.contacts
            ScrollBar.vertical: ScrollBar {}

            delegate: RowLayout {
                id: person
                required property var modelData
                width: people.width

                Label { Layout.fillWidth: true; text: person.modelData.login; elide: Text.ElideRight }
                Button {
                    visible: people.requests
                    enabled: dialog.available
                    text: qsTr("Принять")
                    onClicked: dialog.client.respond(person.modelData.id, true)
                }
                ToolButton {
                    enabled: dialog.available
                    text: people.requests ? qsTr("Отклонить") : qsTr("Удалить")
                    onClicked: {
                        if (people.requests)
                            dialog.client.respond(person.modelData.id, false)
                        else
                            dialog.client.deleteContact(person.modelData.id)
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                visible: !people.count
                color: palette.placeholderText
                text: people.requests ? qsTr("Нет новых заявок") : qsTr("Отправьте приглашение по логину")
            }
        }
    }
}
