import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    required property var client

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 430
    modal: true
    title: qsTr("Новый секретный чат")
    standardButtons: Dialog.Ok | Dialog.Cancel

    onAccepted: {
        if (contact.currentIndex >= 0 && !client.busy)
            client.createChat(contact.currentValue, algorithm.currentValue, mode.currentValue, paddingBox.currentValue)
    }

    component Option: ComboBox {
        Layout.fillWidth: true
        textRole: "label"
        valueRole: "value"
    }

    GridLayout {
        columns: 2
        columnSpacing: 18
        rowSpacing: 12

        Label { text: qsTr("Собеседник") }
        Option {
            id: contact
            model: dialog.client.contacts
            textRole: "login"
            valueRole: "id"
        }

        Label { text: qsTr("Алгоритм") }
        Option { id: algorithm; model: dialog.client.algorithms }

        Label { text: qsTr("Режим") }
        Option { id: mode; model: dialog.client.modes }

        Label { text: qsTr("Набивка") }
        Option { id: paddingBox; model: dialog.client.paddings }
    }
}
