import QtQuick
import QtQuick.Layouts

DialogLayer {
    id: archive
    key: "archive"
    glyph: "folder"
    title: qsTr("보관함")
    dialogWidth: 680
    property var entries: []
    property string query: ""
    property string gameTag: ""
    // The recording whose part is being chosen, and the chosen part in seconds.
    property string trimPath: ""
    property real trimDuration: 0
    property real trimStart: 0
    property real trimEnd: 0
    readonly property var visibleEntries: {
        const q = archive.query.trim().toLowerCase()
        return q.length === 0 ? archive.entries : archive.entries.filter(e => String(e.name).toLowerCase().indexOf(q) >= 0)
    }
    function refresh() { entries = framedoubler.captureArchive(); gameTag = framedoubler.captureGameTag() }
    function clock(s) { const m = Math.floor(s / 60), r = Math.floor(s % 60); return m + ":" + (r < 10 ? "0" : "") + r }
    function openTrim(entry) {
        if (archive.trimPath === entry.path) { archive.trimPath = ""; return }
        const seconds = Number(framedoubler.captureClipDuration(entry.path) || 0)
        archive.trimPath = seconds > 1 ? entry.path : ""
        archive.trimDuration = seconds
        archive.trimStart = 0
        archive.trimEnd = seconds
    }
    onShownChanged: if (shown) refresh(); else trimPath = ""
    Connections {
        target: framedoubler
        ignoreUnknownSignals: true
        function onNotice() { if (archive.shown) archive.refresh() }
    }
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
        VRow {
            label: qsTr("찾기")
            hint: qsTr("녹화·리플레이·스크린샷 이름에는 저장한 게임 프리셋 이름이 들어갑니다.")
            RowLayout {
                spacing: 6
                DialogTextField {
                    id: search
                    objectName: "archive-search"
                    implicitWidth: 200
                    placeholder: qsTr("파일 이름이나 게임 이름")
                    onTyped: text => archive.query = text
                }
                VButton {
                    objectName: "archive-game"
                    visible: archive.gameTag.length > 0
                    ghost: true
                    text: archive.gameTag
                    onClicked: { search.text = archive.gameTag; archive.query = archive.gameTag }
                }
            }
        }
    }
    DialogGroup {
        VRow {
            visible: framedoubler.captureClipsSaving > 0
            label: qsTr("保存中…")
        }
        VRow {
            visible: archive.visibleEntries.length === 0
            label: archive.entries.length === 0 ? qsTr("저장한 녹화나 스크린샷이 없습니다.") : qsTr("찾는 파일이 없습니다.")
        }
        Repeater {
            model: archive.visibleEntries
            ColumnLayout {
                id: entry
                required property var modelData
                readonly property bool trimming: archive.trimPath === modelData.path
                Layout.fillWidth: true
                spacing: 4
                VRow {
                    label: entry.modelData.name
                    hint: entry.modelData.date + " · " + entry.modelData.size
                    RowLayout {
                        spacing: 6
                        VButton {
                            objectName: "archive-trim"
                            visible: entry.modelData.video === true
                            ghost: true
                            text: qsTr("구간 저장")
                            onClicked: archive.openTrim(entry.modelData)
                        }
                        VButton { text: qsTr("打开"); onClicked: framedoubler.openCaptureArtifact(entry.modelData.path) }
                    }
                }
                ColumnLayout {
                    visible: entry.trimming
                    Layout.fillWidth: true
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    Layout.bottomMargin: 8
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { text: qsTr("시작"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12; Layout.preferredWidth: 34 }
                        VSlider {
                            objectName: "archive-trim-start"
                            Layout.fillWidth: true
                            from: 0; to: Math.max(1, archive.trimDuration); stepSize: 1
                            value: archive.trimStart
                            onMoved: value => archive.trimStart = Math.max(0, Math.min(value, archive.trimEnd - 1))
                        }
                        Text { text: archive.clock(archive.trimStart); color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12; Layout.preferredWidth: 44 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { text: qsTr("끝"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12; Layout.preferredWidth: 34 }
                        VSlider {
                            objectName: "archive-trim-end"
                            Layout.fillWidth: true
                            from: 0; to: Math.max(1, archive.trimDuration); stepSize: 1
                            value: archive.trimEnd
                            onMoved: value => archive.trimEnd = Math.min(archive.trimDuration, Math.max(value, archive.trimStart + 1))
                        }
                        Text { text: archive.clock(archive.trimEnd); color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12; Layout.preferredWidth: 44 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("다시 인코딩하지 않아 바로 저장됩니다. 시작은 바로 앞 키프레임에 맞춰집니다.")
                            color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 11
                        }
                        VButton {
                            objectName: "archive-trim-save"
                            primary: true
                            text: qsTr("%1초 저장").arg(Math.round(archive.trimEnd - archive.trimStart))
                            onClicked: { if (framedoubler.trimCaptureClip(archive.trimPath, archive.trimStart, archive.trimEnd)) archive.trimPath = "" }
                        }
                    }
                }
            }
        }
    }
}
