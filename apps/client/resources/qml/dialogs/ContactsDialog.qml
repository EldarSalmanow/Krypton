import QtQuick
import QtQuick.Controls

Dialog {
    required property var backend
    property string contactId
    title: "Удалить контакт и закрыть общие чаты?"
    modal: true
    standardButtons: Dialog.Yes | Dialog.No
    onAccepted: backend.removeContact(contactId)
}
