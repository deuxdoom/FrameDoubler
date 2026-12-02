// Professional-view audioCol controls; settings remain in the shared bridge.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Effects

ColumnLayout {
    id: audioCol
    Layout.fillWidth: true
    spacing: 6
    VEyebrow { text: qsTr("신호 레벨"); visible: framedoubler.sourceKind === "capture" && !FdFavorites.filtering }
    VGroup {
        visible: framedoubler.sourceKind === "capture" && !FdFavorites.filtering
        FdAudioMeters { Layout.fillWidth: true }
    }
    VGroup {
        VRow {
            favoriteKey: "audio.volume"
            label: qsTr("音量")
            value: Math.round(framedoubler.volume * 100) + "%"
            VSlider {
                implicitWidth: 150
                from: 0; to: framedoubler.maximumVolume; value: framedoubler.volume; inputScale: 100
                defaultValue: 1
                onMoved: value => framedoubler.volume = value
            }
        }
        VRow {
            favoriteKey: "audio.mute"
            label: qsTr("静音")
            VSwitch {
                checked: framedoubler.muted
                onToggled: checked => framedoubler.muted = checked
            }
        }
        VRow {
            visible: framedoubler.sourceKind === "capture"
            favoriteKey: "audio.monitor"
            label: qsTr("本机音频监听")
            hint: qsTr("关闭后仍可录制和保存回放；本机不播放采集声音")
            VSwitch {
                objectName: "pro-capture-audio-monitor"
                checked: framedoubler.preferences.captureAudioMonitor !== false
                onToggled: v => framedoubler.setPreference("captureAudioMonitor", v)
            }
        }
        VRow {
            favoriteKey: "audio.sync"
            label: qsTr("声音同步")
            hint: framedoubler.audioSyncMode === 0 ? (framedoubler.audioSyncLive ? qsTr("软件估算补偿 ") + framedoubler.audioCompensationMs.toFixed(0) + " ms" : qsTr("自动估算 · 采集卡 / PS5 实时输入时生效"))
                  : framedoubler.audioSyncMode === 1 ? qsTr("手动偏移 · 实时输入时生效") : qsTr("关闭补偿")
            VSeg {
                options: [{ id: "0", label: qsTr("自动估算") }, { id: "1", label: qsTr("手动") }, { id: "2", label: qsTr("关闭", "off") }]
                current: String(framedoubler.audioSyncMode)
                onPicked: id => framedoubler.audioSyncMode = Number(id)
            }
        }
        VRow {
            favoriteKey: "audio.offset"
            label: qsTr("音频偏移")
            hint: qsTr("正值延后音频")
            value: framedoubler.audioOffsetMs + " ms"
            VSlider {
                implicitWidth: 150
                center: true
                from: -250; to: 250; value: framedoubler.audioOffsetMs; enabledControl: framedoubler.audioSyncMode === 1
                onMoved: value => framedoubler.audioOffsetMs = Math.round(value)
            }
        }
    }
    // FrameDoubler (from PushFPS, todo P3-5): sound profile and custom EQ, also kept in recordings.
    VGroup {
        FdSoundProfile { Layout.fillWidth: true }
    }
    // The track list stays in its own tab: it has no star.
    VEyebrow { text: qsTr("音轨"); visible: !FdFavorites.filtering }
    Text {
        visible: framedoubler.audioTracks.length === 0 && !FdFavorites.filtering
        text: qsTr("当前源没有可选音轨。")
        color: Theme.t3
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsSmall
    }
    Repeater {
        model: framedoubler.audioTracks
        delegate: Rectangle {
            required property var modelData
            Layout.fillWidth: true
            visible: !FdFavorites.filtering
            implicitHeight: 44
            radius: 12
            color: Theme.card2
            border.width: 1
            border.color: framedoubler.selectedAudioTrack === modelData.index ? Theme.accent : Theme.stroke
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 12
                VEqBars {
                    active: framedoubler.selectedAudioTrack === modelData.index && framedoubler.running && !framedoubler.paused
                    opacity: framedoubler.selectedAudioTrack === modelData.index ? 1 : 0.6
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: modelData.label
                        color: Theme.t1
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsBody
                    }
                    Text {
                        text: modelData.channels > 0 ? modelData.channels + qsTr(" 声道") : ""
                        color: Theme.t3
                        font.family: Theme.fontUi
                        font.pixelSize: 11
                    }
                }
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: framedoubler.selectedAudioTrack = modelData.index }
        }
    }
}
