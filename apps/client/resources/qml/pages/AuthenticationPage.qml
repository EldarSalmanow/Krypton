import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    required property var backend
    property bool registration: false

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 440)
        height: form.implicitHeight + 64
        radius: 20
        color: Theme.panel
        border.color: "#2b3a48"

        ColumnLayout {
            id: form
            anchors.fill: parent
            anchors.margins: 32
            spacing: 12
            Label {
                text: page.registration ? "Создать аккаунт" : "Вход в Krypton"
                font.pixelSize: 28
                font.bold: true
            }
            Label { text: "Адрес сервера"; color: Theme.mutedText }
            TextField {
                id: address
                Layout.fillWidth: true
                text: "127.0.0.1:50051"
                selectByMouse: true
            }
            TextField {
                id: login
                Layout.fillWidth: true
                placeholderText: "Логин"
                selectByMouse: true
                onAccepted: password.forceActiveFocus()
            }
            TextField {
                id: password
                Layout.fillWidth: true
                placeholderText: "Пароль"
                echoMode: TextInput.Password
                onAccepted: if (submit.enabled) submit.clicked()
            }
            Button {
                id: submit
                Layout.fillWidth: true
                highlighted: true
                text: page.registration ? "Зарегистрироваться" : "Войти"
                enabled: !page.backend.busy && address.text.trim().length > 0 &&
                         login.text.trim().length > 0 && password.text.length > 0
                onClicked: page.backend.authenticate(address.text, login.text, password.text, page.registration)
            }
            Button {
                Layout.alignment: Qt.AlignHCenter
                flat: true
                enabled: !page.backend.busy
                text: page.registration ? "Уже есть аккаунт" : "Создать аккаунт"
                onClicked: {
                    page.registration = !page.registration
                    page.backend.clearError()
                }
            }
        }
    }
}
