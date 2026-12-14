import QtQuick
import QtQuick.Controls

Item {
    id: message
    required property var dataRow
    readonly property real maxWidth: Math.max(80, width * 0.8 - 32)
    signal exportRequested(var row, string name)

    implicitHeight: bubble.height

    Rectangle {
        id: bubble
        x: message.dataRow.outgoing ? message.width - width - 12 : 0
        width: content.width + 24
        height: content.height + 20
        radius: 12
        color: message.dataRow.outgoing ? "#20453f" : palette.alternateBase

        Column {
            id: content
            x: 12
            y: 10
            spacing: 6

            Label {
                visible: !message.dataRow.name
                width: Math.min(implicitWidth, message.maxWidth)
                text: message.dataRow.text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }

            Image {
                objectName: "attachmentPreview"
                source: message.dataRow.preview
                visible: !!message.dataRow.preview
                width: Math.min(implicitWidth, message.maxWidth)
                height: implicitWidth ? width * implicitHeight / implicitWidth : 0
                fillMode: Image.PreserveAspectFit
            }

            Button {
                visible: !!message.dataRow.name
                width: Math.min(implicitWidth, message.maxWidth)
                text: message.dataRow.name
                onClicked: message.exportRequested(message.dataRow.row, message.dataRow.name)
            }

            Label {
                text: message.dataRow.time
                color: palette.placeholderText
                font.pixelSize: 11
            }
        }
    }
}
