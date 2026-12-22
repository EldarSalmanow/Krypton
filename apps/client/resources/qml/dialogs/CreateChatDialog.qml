import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Krypton.ViewModels

Dialog {
    id: dialog
    required property ChatViewModel viewModel
    required property var contacts
    required property bool available

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: 430
    modal: true
    title: qsTr("Новый секретный чат")
    footer: DialogButtonBox {
        Button {
            text: qsTr("Создать")
            enabled: contact.currentIndex >= 0 && dialog.available
            DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
            onClicked: dialog.viewModel.createChat(contact.currentValue, algorithm.currentValue,
                                                mode.currentValue, paddingBox.currentValue)
        }
        Button {
            text: qsTr("Отмена")
            DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
        }
    }

    Connections {
        target: dialog.viewModel
        function onChatCreated() { dialog.close() }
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
            model: dialog.contacts
            textRole: "login"
            valueRole: "id"
        }

        Label { text: qsTr("Алгоритм") }
        Option { id: algorithm; model: dialog.viewModel.algorithms }

        Label { text: qsTr("Режим") }
        Option { id: mode; model: dialog.viewModel.modes }

        Label { text: qsTr("Набивка") }
        Option { id: paddingBox; model: dialog.viewModel.paddings }
    }
}
