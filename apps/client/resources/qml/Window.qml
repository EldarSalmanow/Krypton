import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    required property var client

    width: 1080
    height: 720
    minimumWidth: 730
    minimumHeight: 520
    visible: true
    title: "Krypton"
    color: palette.window

    palette.window: "#131822"
    palette.base: "#1b2230"
    palette.alternateBase: "#222c3d"
    palette.button: "#253145"
    palette.buttonText: "#edf1f8"
    palette.text: "#edf1f8"
    palette.windowText: "#edf1f8"
    palette.highlight: "#83e1c3"
    palette.highlightedText: "#13251f"
    palette.placeholderText: "#a6afbe"

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: window.client.login ? workspace : login
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: visible ? errorRow.implicitHeight + 12 : 0
            color: "#482c38"
            visible: window.client.error.length > 0

            RowLayout {
                id: errorRow
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 8

                Label {
                    Layout.fillWidth: true
                    text: window.client.error
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }
                ToolButton {
                    text: qsTr("Закрыть")
                    onClicked: window.client.clearError()
                }
            }
        }
    }

    Component {
        id: login
        Login { client: window.client }
    }

    Component {
        id: workspace
        Workspace { client: window.client }
    }

    onClosing: window.client.logout()
}
