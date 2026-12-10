import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page

    required property var client

    Pane {
        anchors.centerIn: parent
        width: Math.min(parent.width - 40, 378)
        padding: 28

        background: Rectangle {
            color: "#1b2230"
            border.color: "#303e55"
            radius: 16
        }

        ColumnLayout {
            width: parent.width
            spacing: 12

            Label {
                text: "Krypton"
                font.pixelSize: 32
                font.bold: true
                color: "#a5efd9"
            }
            Label {
                text: qsTr("Вход в аккаунт")
                font.pixelSize: 17
                Layout.bottomMargin: 6
            }
            Label { text: qsTr("Адрес сервера") }
            TextField {
                id: address
                Layout.fillWidth: true
                text: "127.0.0.1:50051"
                selectByMouse: true
                enabled: !page.client.busy
            }

            Label { text: qsTr("Логин") }
            TextField {
                id: login
                Layout.fillWidth: true
                placeholderText: qsTr("Логин")
                selectByMouse: true
                enabled: !page.client.busy
                Component.onCompleted: forceActiveFocus()
                onAccepted: password.forceActiveFocus()
            }

            Label { text: qsTr("Пароль") }
            TextField {
                id: password
                Layout.fillWidth: true
                placeholderText: qsTr("Пароль")
                echoMode: TextInput.Password
                enabled: !page.client.busy
                onAccepted: page.authenticate(false)
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 10

                Button {
                    id: signIn
                    Layout.fillWidth: true
                    text: qsTr("Войти")
                    highlighted: true
                    enabled: !page.client.busy && login.text.length > 0 && password.text.length > 0
                    onClicked: page.authenticate(false)
                }
                Button {
                    Layout.fillWidth: true
                    text: qsTr("Регистрация")
                    enabled: signIn.enabled
                    onClicked: page.authenticate(true)
                }
                BusyIndicator {
                    running: page.client.busy
                    visible: running
                    Layout.preferredWidth: 26
                    Layout.preferredHeight: 26
                }
            }
        }
    }

    function authenticate(registration) {
        client.authenticate(address.text, login.text, password.text, registration)
    }
}
