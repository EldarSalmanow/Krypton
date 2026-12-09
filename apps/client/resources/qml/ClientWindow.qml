import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window
    required property var backend

    width: 1120
    height: 760
    minimumWidth: 860
    minimumHeight: 580
    visible: true
    title: "Krypton"
    color: Theme.background

    Material.theme: Material.Dark
    Material.primary: Theme.panel
    Material.accent: Theme.accent
    Material.background: Theme.background

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 20
            spacing: 12
            Label {
                text: "Krypton"
                font.pixelSize: 24
                font.bold: true
                color: Theme.accent
            }
            Item { Layout.fillWidth: true }
            Label { text: window.backend.login }
            Button {
                text: "Обновить соединение"
                visible: window.backend.login.length > 0
                enabled: !window.backend.busy
                onClicked: window.backend.reconnect()
            }
            Button {
                text: "Выйти"
                visible: window.backend.login.length > 0
                onClicked: window.backend.logout()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: notice.implicitHeight + 12
            color: "#502c36"
            visible: window.backend.error.length > 0
            RowLayout {
                id: notice
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 10
                Label {
                    Layout.fillWidth: true
                    text: window.backend.error
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                }
                ToolButton { text: "Закрыть"; onClicked: window.backend.clearError() }
            }
        }

        Loader {
            Layout.fillHeight: true
            Layout.fillWidth: true
            sourceComponent: window.backend.login.length ? chatWorkspace : authenticationPage
        }
    }

    Component {
        id: authenticationPage
        AuthenticationPage { backend: window.backend }
    }
    Component {
        id: chatWorkspace
        ChatWorkspace { backend: window.backend }
    }
}
