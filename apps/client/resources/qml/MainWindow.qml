pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Krypton.ViewModels
import "pages"

ApplicationWindow {
    id: window
    required property MainViewModel viewModel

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
        sourceComponent: window.viewModel.auth.currentLogin ? workspace : login
    }

    Component {
        id: login
        AuthPage {
            viewModel: window.viewModel.auth
            busy: window.viewModel.busy
            onModeChanged: window.viewModel.clearError()
        }
    }
    Component { id: workspace; MessengerPage { viewModel: window.viewModel } }

    footer: ToolBar {
        visible: window.viewModel.error.length > 0
        background: Rectangle { color: "#532c39" }
        RowLayout {
            anchors.fill: parent
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                text: window.viewModel.error
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            ToolButton { text: qsTr("Закрыть"); onClicked: window.viewModel.clearError() }
        }
    }
}
