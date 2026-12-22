import QtQuick
import QtQuick.Controls

Item {
    id: message
    required property var rowId
    required property bool outgoing
    required property string fileName
    required property string text
    required property string preview
    required property string time

    readonly property real maxWidth: Math.max(80, width * 0.8 - 32)
    signal exportRequested(var row, string name)

    implicitHeight: bubble.height

    Rectangle {
        id: bubble
        x: message.outgoing ? message.width - width - 12 : 0
        width: content.width + 24
        height: content.height + 20
        radius: 12
        color: message.outgoing ? "#20453f" : palette.alternateBase

        Column {
            id: content
            x: 12
            y: 10
            spacing: 6

            Label {
                visible: !message.fileName
                width: Math.min(implicitWidth, message.maxWidth)
                text: message.text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }

            Image {
                objectName: "attachmentPreview"
                source: message.preview
                visible: !!message.preview
                width: Math.min(implicitWidth, message.maxWidth)
                height: implicitWidth ? width * implicitHeight / implicitWidth : 0
                fillMode: Image.PreserveAspectFit
            }

            Button {
                visible: !!message.fileName
                width: Math.min(implicitWidth, message.maxWidth)
                text: message.fileName
                onClicked: message.exportRequested(message.rowId, message.fileName)
            }

            Label {
                text: message.time
                color: palette.placeholderText
                font.pixelSize: 11
            }
        }
    }
}
