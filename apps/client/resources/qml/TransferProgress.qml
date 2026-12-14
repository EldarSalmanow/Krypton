import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root

    required property var operation
    signal cancelled()

    Label {
        text: root.operation.peer + "  ·  " + root.operation.stage
        textFormat: Text.PlainText
        elide: Text.ElideRight
        Layout.maximumWidth: 230
    }

    ProgressBar {
        Layout.fillWidth: true
        value: root.operation.value
    }

    Label { text: Math.round(root.operation.value * 100) + "%" }
    ToolButton { text: qsTr("Отменить"); onClicked: root.cancelled() }
}
