import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    required property var client
    property bool registration: false

    function submit() {
        if (submitButton.enabled)
            client.authenticate(address.text, login.text, password.text, registration)
    }

    Rectangle {
        width: 406
        height: form.implicitHeight + 64
        anchors.centerIn: parent
        radius: 20
        color: palette.base
        border.color: palette.mid

        ColumnLayout {
            id: form
            anchors.fill: parent
            anchors.margins: 32
            spacing: 12

            Label {
                text: "Krypton"
                color: palette.highlight
                font.bold: true
                font.pixelSize: 32
            }
            Label {
                Layout.bottomMargin: 10
                text: page.registration ? qsTr("Создание аккаунта") : qsTr("Вход в защищённые чаты")
                color: palette.placeholderText
            }

            Label { text: qsTr("Сервер") }
            TextField {
                padding: 8
                id: address
                Layout.fillWidth: true
                text: "127.0.0.1:50051"
                onAccepted: login.forceActiveFocus()
            }

            Label { text: qsTr("Логин") }
            TextField {
                padding: 8
                id: login
                Layout.fillWidth: true
                placeholderText: qsTr("От 3 до 32 символов")
                maximumLength: 32
                Component.onCompleted: forceActiveFocus()
                onAccepted: password.forceActiveFocus()
            }

            Label { text: qsTr("Пароль") }
            TextField {
                padding: 8
                id: password
                Layout.fillWidth: true
                echoMode: TextInput.Password
                onAccepted: page.submit()
            }

            PrimaryButton {
                id: submitButton
                Layout.fillWidth: true
                Layout.topMargin: 8
                enabled: !page.client.busy && address.text.trim() && login.text.trim() && password.length > 0
                text: page.client.busy ? qsTr("Подключение…")
                       : page.registration ? qsTr("Зарегистрироваться") : qsTr("Войти")
                onClicked: page.submit()
            }
            ToolButton {
                Layout.alignment: Qt.AlignHCenter
                enabled: !page.client.busy
                text: page.registration ? qsTr("Уже есть аккаунт? Войти") : qsTr("Создать аккаунт")
                onClicked: {
                    page.client.clearError()
                    page.registration = !page.registration
                }
            }
        }
    }
}
