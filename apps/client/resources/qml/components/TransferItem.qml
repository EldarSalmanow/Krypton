import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root

    required property var transfer
    signal cancelRequested()

    Label {
        text: root.transfer.peer + "  ·  " + root.transfer.stage
        textFormat: Text.PlainText
        elide: Text.ElideRight
        Layout.maximumWidth: 230
    }

    ProgressBar {
        Layout.fillWidth: true
        value: root.transfer.progress
    }

    Label { text: Math.round(root.transfer.progress * 100) + "%" }
    ToolButton { text: qsTr("Отменить"); onClicked: root.cancelRequested() }
}
