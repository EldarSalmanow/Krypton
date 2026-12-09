import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: messageRow
    required property var message
    signal saveRequested(string messageId)
    height: messageBubble.height
    Rectangle {
        id: messageBubble
        x: messageRow.message.outgoing ? parent.width - width - 10 : 0
        width: Math.min(parent.width * 0.83, 430)
        height: messageContent.implicitHeight + 20
        radius: 12
        color: messageRow.message.outgoing ? "#21453f" : "#243344"
        ColumnLayout {
            id: messageContent
            width: parent.width - 24
            x: 12
            y: 10
            spacing: 6
            Label {
                Layout.fillWidth: true
                text: messageRow.message.name || messageRow.message.text
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            Image {
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? 160 : 0
                visible: messageRow.message.preview.length > 0
                source: messageRow.message.preview
                fillMode: Image.PreserveAspectFit
                horizontalAlignment: Image.AlignLeft
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    visible: messageRow.message.name.length > 0
                    text: "Сохранить файл"
                    onClicked: messageRow.saveRequested(messageRow.message.id)
                }
                Item { Layout.fillWidth: true }
                Label { text: messageRow.message.time; color: Theme.mutedText }
            }
        }
    }
}
