// FrameDoubler status strip (assets/ui/ui-direction.md 7): capture input, output frame rate and
// 1% low, GPU use, recording time (coral) and the output summary. Reported values only; "—" when
// the engine has not measured a value.
import QtQuick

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

    component Item2: Row {
        id: cell
        property string icon
        property string label
        property string value
        property color tint: Theme.t3
        spacing: 6
        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
        VIcon { name: cell.icon; size: 13; color: cell.tint; anchors.verticalCenter: parent.verticalCenter }
        Text {
            text: cell.label
            color: cell.tint
            font.family: Theme.fontUi
            font.pixelSize: 12
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: cell.value
            color: cell.tint === Theme.t3 ? Theme.t2 : cell.tint
            font.family: Theme.fontMono
            font.pixelSize: 12
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 22
        Item2 {
            objectName: "fd-status-input"
            icon: "video"
            label: qsTr("캡처")
            value: framedoubler.hasSource ? (framedoubler.sourceFormatText.length > 0 ? framedoubler.sourceFormatText : framedoubler.sourceSummary) : "—"
        }
        Item2 {
            objectName: "fd-status-output"
            icon: "activity"
            label: qsTr("출력")
            value: framedoubler.hasSource && framedoubler.submitFpsKnown ? framedoubler.submitFps.toFixed(1) + " fps" : "—"
        }
        Item2 {
            icon: "gauge"
            label: qsTr("1% low")
            value: framedoubler.hasSource && framedoubler.submitLowFpsKnown ? framedoubler.submitLowFps.toFixed(1) : "—"
        }
        Item2 {
            icon: "cpu"
            label: "GPU"
            value: framedoubler.gpuUtilizationKnown ? Math.round(framedoubler.gpuUtilization) + " %" : "—"
        }
        Item2 {
            objectName: "fd-status-recording"
            visible: framedoubler.recording
            icon: "camera"
            label: qsTr("녹화")
            value: strip.clock(strip.recordSeconds) + (strip.remainingSeconds < 0 ? ""
                : " · " + qsTr("剩余约 %1").arg(strip.clock(Math.floor(strip.remainingSeconds))))
            tint: Theme.err
        }
    }
    Text {
        anchors.right: parent.right
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, strip.width * 0.35)
        elide: Text.ElideLeft
        text: framedoubler.hasSource ? framedoubler.outputSummary : ""
        color: Theme.t3
        font.family: Theme.fontMono
        font.pixelSize: 12
    }
}
