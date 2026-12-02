// FrameDoubler status strip (assets/ui/ui-direction.md 7): capture input, output frame rate and
// 1% low, GPU use, capture audio format, recording time (coral) and the output summary. Reported values only; "—" when
// the engine has not measured a value.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: strip
    height: 28
    color: Theme.bgOuter

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Theme.stroke
    }

    readonly property int recordSeconds: Math.max(0, Math.floor((framedoubler.recordingState && framedoubler.recordingState.seconds) || 0))
    readonly property real remainingSeconds: Number(framedoubler.recordingState?.remainingSeconds ?? -1)
    function clock(total) {
        const h = Math.floor(total / 3600), m = Math.floor(total / 60) % 60, s = total % 60
        return (h > 0 ? h + ":" : "") + String(m).padStart(2, "0") + ":" + String(s).padStart(2, "0")
    }

    // A cell that may give up room (shrink) cuts its value short; the others keep their width.
    component Item2: RowLayout {
        id: cell
        property string icon
        property string label
        property string value
        property color tint: Theme.t3
        property color valueColor: Theme.t1
        property bool mono: true
        property bool shrink: false
        readonly property bool known: value !== "" && value !== "—"
        readonly property alias truncated: cellValue.truncated
        spacing: 6
        Layout.fillWidth: shrink
        Layout.minimumWidth: shrink ? Math.min(implicitWidth, cellLabel.implicitWidth + 19 + 56) : implicitWidth
        Layout.maximumWidth: implicitWidth
        VIcon { name: cell.icon; size: 13; color: cell.known ? cell.tint : Theme.t3; Layout.alignment: Qt.AlignVCenter }
        Text {
            id: cellLabel
            text: cell.label
            color: Theme.t3
            font.family: Theme.fontUi
            font.pixelSize: 12
        }
        Text {
            id: cellValue
            Layout.fillWidth: cell.shrink
            Layout.minimumWidth: 0
            elide: Text.ElideRight
            text: cell.known ? cell.value : "—"
            color: cell.known ? cell.valueColor : Theme.t3
            font.family: cell.mono ? Theme.fontMono : Theme.fontUi
            font.pixelSize: 12
            HoverHandler { id: cellHover }
            ToolTip.visible: cellHover.hovered && truncated
            ToolTip.text: cell.value
        }
    }
    component Gap: Item { Layout.fillWidth: true; Layout.minimumWidth: 14 }

    // Spread like the reference strip; the icon colour says what kind of figure it is.
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 0
        Item2 {
            objectName: "fd-status-input"
            shrink: true
            icon: "video"
            tint: "#8CDBD9"
            label: qsTr("캡처")
            value: framedoubler.captureState === "live" || framedoubler.captureState === "black"
                   ? (framedoubler.sourceFormatText.length > 0 ? framedoubler.sourceFormatText : framedoubler.sourceSummary)
                   : framedoubler.captureState === "idle" ? "—" : framedoubler.captureStateText
            mono: framedoubler.captureState === "live" || framedoubler.captureState === "black"
            valueColor: framedoubler.captureStateLevel === "err" ? Theme.err
                        : framedoubler.captureStateLevel === "warn" && framedoubler.captureState !== "black" ? Theme.warn : Theme.t1
        }
        Gap {}
        Item2 {
            objectName: "fd-status-output"
            icon: "activity"
            tint: Theme.accent
            label: qsTr("출력")
            value: framedoubler.hasSource && framedoubler.submitFpsKnown ? framedoubler.submitFps.toFixed(1) + " fps" : "—"
        }
        Gap {}
        Item2 {
            icon: "gauge"
            tint: Theme.ok
            label: qsTr("1% low")
            value: framedoubler.hasSource && framedoubler.submitLowFpsKnown ? framedoubler.submitLowFps.toFixed(1) : "—"
        }
        Gap {}
        Item2 {
            icon: "cpu"
            tint: "#C7AEF8"
            label: "GPU"
            value: framedoubler.gpuUtilizationKnown ? Math.round(framedoubler.gpuUtilization) + " %" : "—"
        }
        Gap {}
        Item2 {
            objectName: "fd-status-audio"
            shrink: true
            icon: "vol"
            tint: "#97C6FF"
            label: qsTr("音频")
            value: framedoubler.hasSource ? framedoubler.captureAudioFormatText : "—"
        }
        Gap { visible: saving.visible }
        // Recording and replay saving: never cut, the other cells give way.
        Item2 {
            id: saving
            objectName: "fd-status-recording"
            readonly property var rec: framedoubler.recordingState || ({})
            readonly property bool replaySaving: framedoubler.replayState?.saving === true
            readonly property bool writing: rec.active === true && rec.writing === true && rec.finishing !== true
            visible: rec.active === true || rec.finishing === true || replaySaving
            icon: "camera"
            tint: Theme.err
            label: rec.active === true || rec.finishing === true ? qsTr("녹화") : qsTr("리플레이")
            mono: writing
            value: rec.finishing === true ? qsTr("마무리 중")
                 : rec.active === true ? (writing ? strip.clock(strip.recordSeconds) + (strip.remainingSeconds < 0 ? ""
                       : " · " + qsTr("剩余约 %1").arg(strip.clock(Math.floor(strip.remainingSeconds)))) : qsTr("준비 중"))
                 : qsTr("저장 중")
        }
        Gap { visible: summary.text !== "" }
        Text {
            id: summary
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.maximumWidth: Math.min(implicitWidth, strip.width * 0.3)
            elide: Text.ElideLeft
            text: framedoubler.hasSource ? framedoubler.outputSummary : ""
            color: Theme.t3
            font.family: Theme.fontMono
            font.pixelSize: 12
        }
    }
}
