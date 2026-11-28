import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card
    property int lastSaved: 0
    property string path: ""
    readonly property bool videoCover: visible
    readonly property int coverRadius: radius
    width: 348
    height: details.implicitHeight + 28
    radius: 12
    color: Theme.card2
    border.color: Theme.stroke
    visible: false

    Connections {
        target: framedoubler
        function onRecordingChanged() {
            const state = framedoubler.recordingState
            const count = Number(state.saved || 0)
            if (count <= card.lastSaved) return
            card.lastSaved = count
            card.path = String(state.savedPath || "")
            card.visible = card.path.length > 0
            disappear.restart()
        }
    }
    Timer { id: disappear; interval: 9000; onTriggered: if (!hover.hovered) card.visible = false }
    HoverHandler { id: hover; onHoveredChanged: if (!hovered && card.visible) disappear.restart() }
    ColumnLayout {
        id: details
        x: 14
        y: 14
        width: parent.width - 28
        spacing: 7
        Text {
            text: qsTr("녹화 저장됨")
            color: Theme.t1
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsBody
            font.bold: true
        }
        Text {
            text: card.path.split(/[\\/]/).pop()
            elide: Text.ElideMiddle
            Layout.fillWidth: true
            color: Theme.t2
            font.family: Theme.fontMono
            font.pixelSize: Theme.fsSmall
        }
        RowLayout {
            VButton { text: qsTr("打开"); onClicked: framedoubler.openCaptureArtifact(card.path) }
            VButton { text: qsTr("보관함"); ghost: true; onClicked: { card.visible = false; framedoubler.navigate("archive") } }
            Item { Layout.fillWidth: true }
            VButton { text: qsTr("关闭"); ghost: true; onClicked: card.visible = false }
        }
    }
}
