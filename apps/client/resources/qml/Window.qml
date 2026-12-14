pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    required property var client

    title: "Krypton"
    width: 1080
    height: 720
    minimumWidth: 790
    minimumHeight: 550
    visible: true
    color: palette.window
    font.pixelSize: 15

    palette.window: "#10151f"
    palette.base: "#181f2d"
    palette.alternateBase: "#212b3b"
    palette.button: "#273347"
    palette.buttonText: "#edf3fc"
    palette.text: "#edf3fc"
    palette.windowText: "#edf3fc"
    palette.highlight: "#77e1c3"
    palette.highlightedText: "#0e302b"
    palette.placeholderText: "#96a7bf"
    palette.mid: "#354257"

    Loader {
        anchors.fill: parent
        sourceComponent: window.client.login ? workspace : login
    }

    Component { id: login; Login { client: window.client } }
    Component { id: workspace; Workspace { client: window.client } }

    footer: ToolBar {
        visible: window.client.error.length > 0
        background: Rectangle { color: "#532c39" }
        RowLayout {
            anchors.fill: parent
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                text: window.client.error
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            ToolButton { text: qsTr("Закрыть"); onClicked: window.client.clearError() }
        }
    }
}
