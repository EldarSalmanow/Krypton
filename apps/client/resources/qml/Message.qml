import QtQuick
import QtQuick.Controls

Item {
    id: message

    required property var dataRow
    signal exportRequested(string id, string name)

    implicitHeight: bubble.height

    Rectangle {
        id: bubble
        width: Math.min(message.width * 0.78, Math.max(100, content.implicitWidth + 24))
        height: content.implicitHeight + 20
        x: message.dataRow.outgoing ? message.width - width - 10 : 0
        color: message.dataRow.outgoing ? "#244744" : "#222d40"
        radius: 10

        Column {
            id: content
            x: 12
            y: 10
            spacing: 6

            Label {
                width: Math.min(implicitWidth, Math.max(76, message.width * 0.78 - 24))
                visible: !message.dataRow.name
                text: message.dataRow.text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }

            Image {
                visible: !!message.dataRow.preview
                source: message.dataRow.preview
                width: Math.min(implicitWidth, Math.max(76, message.width * 0.78 - 24), 320)
                height: visible && implicitWidth > 0 ? width * implicitHeight / implicitWidth : 0
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }

            Button {
                visible: !!message.dataRow.name
                width: Math.min(implicitWidth, Math.max(76, message.width * 0.78 - 24))
                text: message.dataRow.name
                onClicked: message.exportRequested(message.dataRow.id, message.dataRow.name)
            }

            Label {
                text: message.dataRow.time
                color: "#c4cdda"
                font.pixelSize: 11
            }
        }
    }
}
