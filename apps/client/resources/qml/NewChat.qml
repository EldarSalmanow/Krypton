import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog

    required property var client

    title: qsTr("Новый чат")
    modal: true
    width: 390
    standardButtons: Dialog.Ok | Dialog.Cancel
    onAccepted: {
        if (contact.currentIndex >= 0 && !client.busy)
            client.createChat(contact.currentValue, algorithm.currentValue, mode.currentValue, paddingBox.currentValue)
    }

    GridLayout {
        width: parent.width
        columns: 2
        columnSpacing: 14
        rowSpacing: 10

        Label { text: qsTr("Собеседник") }
        ComboBox {
            id: contact
            Layout.fillWidth: true
            model: dialog.client.contacts
            textRole: "login"
            valueRole: "id"
        }

        Label { text: qsTr("Алгоритм") }
        ComboBox {
            id: algorithm
            Layout.fillWidth: true
            model: dialog.client.algorithms
            textRole: "label"
            valueRole: "value"
        }

        Label { text: qsTr("Режим") }
        ComboBox {
            id: mode
            Layout.fillWidth: true
            model: dialog.client.modes
            textRole: "label"
            valueRole: "value"
        }

        Label { text: qsTr("Набивка") }
        ComboBox {
            id: paddingBox
            Layout.fillWidth: true
            model: dialog.client.paddings
            textRole: "label"
            valueRole: "value"
        }
    }
}
