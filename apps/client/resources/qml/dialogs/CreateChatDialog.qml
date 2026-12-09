import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Dialog {
    id: dialog
    required property var contacts
    signal chatRequested(string peerId, int algorithm, int mode, int padding)

    title: "Новый секретный чат"
    modal: true
    standardButtons: Dialog.Ok | Dialog.Cancel
    onAccepted: {
        const contact = dialog.contacts[peer.currentIndex]
        if (contact)
            dialog.chatRequested(contact.id, algorithm.currentIndex, mode.currentIndex, paddingChoice.currentIndex)
    }
    contentItem: GridLayout {
        columns: 2
        columnSpacing: 12
        Label { text: "Контакт" }
        ComboBox { id: peer; Layout.fillWidth: true; model: dialog.contacts; textRole: "login" }
        Label { text: "Алгоритм" }
        ComboBox { id: algorithm; Layout.fillWidth: true; model: ["MacGuffin", "RC6"] }
        Label { text: "Режим" }
        ComboBox { id: mode; Layout.fillWidth: true; model: ["ECB", "CBC", "PCBC", "CFB", "OFB", "CTR", "Random Delta"]; currentIndex: 5 }
        Label { text: "Набивка" }
        ComboBox { id: paddingChoice; Layout.fillWidth: true; model: ["ANSI X.923", "ISO 10126", "PKCS7", "Zeros"]; currentIndex: 2 }
    }
}
