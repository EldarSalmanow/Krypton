import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: workspace
    required property var backend

    RowLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 16

        ChatSidebar {
            Layout.preferredWidth: 286
            Layout.fillHeight: true
            backend: workspace.backend
            onCreateChatRequested: createDialog.open()
            onRemoveContactRequested: contactId => {
                removeDialog.contactId = contactId
                removeDialog.open()
            }
        }
        ConversationPane {
            Layout.fillWidth: true
            Layout.fillHeight: true
            backend: workspace.backend
        }
    }

    CreateChatDialog {
        id: createDialog
        anchors.centerIn: parent
        contacts: workspace.backend.contacts
        onChatRequested: (peerId, algorithm, mode, padding) =>
            workspace.backend.createChat(peerId, algorithm, mode, padding)
    }

    ContactsDialog {
        id: removeDialog
        anchors.centerIn: parent
        backend: workspace.backend
    }
}
