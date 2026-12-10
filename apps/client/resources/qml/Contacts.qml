import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog

    required property var client

    title: qsTr("Контакты")
    modal: true
    width: 460
    standardButtons: Dialog.Close

    ColumnLayout {
        width: parent.width
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: login
                Layout.fillWidth: true
                placeholderText: qsTr("Логин пользователя")
                onAccepted: dialog.invite()
            }
            Button {
                text: qsTr("Пригласить")
                enabled: !dialog.client.busy && login.text.trim().length > 0
                onClicked: dialog.invite()
            }
        }

        Label {
            text: qsTr("Входящие приглашения")
            font.bold: true
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 110
            clip: true
            model: dialog.client.invites
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                Label {
                    Layout.fillWidth: true
                    text: modelData.login
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Button {
                    text: qsTr("Принять")
                    enabled: !dialog.client.busy
                    onClicked: dialog.client.respond(modelData.id, true)
                }
                Button {
                    text: qsTr("Отклонить")
                    enabled: !dialog.client.busy
                    onClicked: dialog.client.respond(modelData.id, false)
                }
            }
        }

        Label {
            text: qsTr("Список контактов")
            font.bold: true
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: 152
            clip: true
            model: dialog.client.contacts
            ScrollBar.vertical: ScrollBar {}
            delegate: RowLayout {
                required property var modelData
                width: ListView.view.width
                Label {
                    Layout.fillWidth: true
                    text: modelData.login
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                Button {
                    text: qsTr("Удалить")
                    enabled: !dialog.client.busy
                    onClicked: dialog.client.deleteContact(modelData.id)
                }
            }
        }
    }

    function invite() {
        if (!client.busy && login.text.trim()) {
            client.invite(login.text)
            login.clear()
        }
    }
}
