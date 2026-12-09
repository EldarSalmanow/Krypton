import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: banner
    required property var backend
    visible: !!backend.upload.stage || !!backend.download.stage
    Repeater {
        model: [banner.backend.upload, banner.backend.download]
        delegate: RowLayout {
            id: progressRow
            required property var modelData
            required property int index
            Layout.fillWidth: true
            visible: !!modelData.stage
            Label { text: progressRow.modelData.stage ?? "" }
            ProgressBar { Layout.fillWidth: true; value: progressRow.modelData.value ?? 0 }
            Button {
                text: "Отмена"
                onClicked: {
                    if (progressRow.index === 0)
                        banner.backend.cancelUpload()
                    else
                        banner.backend.cancelDownload()
                }
            }
        }
    }
}
