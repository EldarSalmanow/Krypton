pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Krypton.ViewModels
import "../chat"
import "../components"

RowLayout {
    id: page
    required property MainViewModel viewModel
    spacing: 0

    ChatSidebar {
        Layout.fillHeight: true
        viewModel: page.viewModel
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.margins: 20
        spacing: 12

        ChatView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            viewModel: page.viewModel.chat
            online: page.viewModel.online
            available: page.viewModel.available
            sending: page.viewModel.transfers.sending
            hasContacts: page.viewModel.contacts.items.length > 0
        }
        Repeater {
            model: page.viewModel.transfers.items
            delegate: TransferItem {
                required property var modelData
                Layout.fillWidth: true
                transfer: modelData
                onCancelRequested: page.viewModel.transfers.cancel(transfer.id)
            }
        }
    }
}
