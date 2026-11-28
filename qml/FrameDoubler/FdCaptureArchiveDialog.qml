import QtQuick
import QtQuick.Layouts

DialogLayer {
    id: archive
    key: "archive"
    glyph: "folder"
    title: qsTr("보관함")
    dialogWidth: 680
    property var entries: []
    function refresh() { entries = framedoubler.captureArchive() }
    onShownChanged: if (shown) refresh()
    actions: [{ label: qsTr("关闭") }, { label: qsTr("새로 고침") }]
    onActionTriggered: label => label === qsTr("새로 고침") ? refresh() : dialogHost.close()

    DialogGroup {
        VRow {
            label: qsTr("녹화 옵션")
            VButton { text: qsTr("打开"); onClicked: archive.dialogHost.open("record") }
        }
        VRow {
            label: qsTr("录制保存位置")
            VButton { text: qsTr("打开"); onClicked: framedoubler.openRecordingDirectory() }
        }
        VRow {
            label: qsTr("截图保存位置")
            VButton { text: qsTr("打开"); onClicked: framedoubler.openScreenshotDirectory() }
        }
    }
    DialogGroup {
        VRow { visible: archive.entries.length === 0; label: qsTr("저장한 녹화나 스크린샷이 없습니다.") }
        Repeater {
            model: archive.entries
            VRow {
                required property var modelData
                label: modelData.name
                hint: modelData.date + " · " + modelData.size
                VButton { text: qsTr("打开"); onClicked: framedoubler.openCaptureArtifact(modelData.path) }
            }
        }
    }
}
