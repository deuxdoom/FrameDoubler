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
    // Microphone for recordings and the instant replay: the same preferences as 설정 → 녹화 → 소리.
    VEyebrow { text: qsTr("마이크"); visible: !FdFavorites.filtering; Layout.topMargin: 6 }
    VGroup {
        objectName: "pro-mic-group"
        VRow {
            favoriteKey: "audio.mic"
            label: qsTr("录制麦克风")
            hint: qsTr("녹화와 즉시 리플레이에 마이크 소리를 함께 넣습니다.")
            VSwitch {
                objectName: "pro-mic"
                checked: framedoubler.recordingMicrophone
                onToggled: v => { framedoubler.setPreference("recordMic", v); if (v) framedoubler.refreshMicrophones() }
            }
        }
        FdMicLevel {
            visible: framedoubler.recordingMicrophone && !FdFavorites.filtering
            Layout.fillWidth: true
            Layout.topMargin: 4
            Layout.bottomMargin: 8
        }
        VRow {
            visible: framedoubler.recordingMicrophone
            onVisibleChanged: if (visible) framedoubler.refreshMicrophones()
            favoriteKey: "audio.mic-device"
            label: qsTr("麦克风设备")
            hint: qsTr("需要在 Windows 设置 → 隐私和安全性 → 麦克风 中允许桌面应用访问")
            VSelect {
                objectName: "pro-mic-device"
                implicitWidth: 180
                options: [{ id: "", label: qsTr("系统默认麦克风") }].concat(framedoubler.microphoneDevices)
                value: (options.find(o => o.id === framedoubler.recordingMicrophoneId)
                        || { label: qsTr("已选设备（未连接）") }).label
                onPicked: id => framedoubler.setPreference("recordMicDevice", id)
            }
        }
        VRow {
            visible: framedoubler.recordingMicrophone
            favoriteKey: "audio.mic-gain"
            label: qsTr("마이크 음량")
            hint: qsTr("녹화와 리플레이에 들어가는 마이크 소리의 크기입니다.")
            value: {
                const db = Number(framedoubler.preferences.micGainDb ?? 0)
                return (db > 0 ? "+" : "") + db + " dB"
            }
            VSlider {
                objectName: "pro-mic-gain"
                implicitWidth: 150
                from: -60; to: 20; stepSize: 1
                valueFromModel: true
                value: Number(framedoubler.preferences.micGainDb ?? 0)
                resettable: true; defaultValue: 0
                live: false
                onMoved: v => framedoubler.setPreference("micGainDb", Math.round(v))
            }
        }
        VRow {
            visible: framedoubler.recordingMicrophone
            favoriteKey: "audio.mic-mute"
            label: qsTr("마이크 음소거")
            hint: qsTr("녹화는 계속하고 마이크 소리만 뺍니다.")
            VSwitch {
                objectName: "pro-mic-mute"
                checked: framedoubler.preferences.micMuted === true
                onToggled: v => framedoubler.setPreference("micMuted", v)
            }
        }
        VRow {
            visible: framedoubler.recordingMicrophone
            favoriteKey: "audio.mic-track"
            label: qsTr("麦克风单独音轨")
            hint: qsTr("2번 오디오 트랙에 따로 저장합니다. 일반 플레이어는 1번 트랙만 재생합니다.")
            VSwitch {
                objectName: "pro-mic-track"
                checked: framedoubler.recordingMicrophoneTrack
                onToggled: v => framedoubler.setPreference("recordMicTrack", v)
            }
        }
        VRow {
            visible: framedoubler.recordingMicrophone
            favoriteKey: "audio.mic-filters"
            label: qsTr("麦克风滤镜")
            hint: {
                const on = []
                if (framedoubler.preferences.micHighPass === true) on.push(qsTr("低频滤除"))
                if (framedoubler.preferences.micEqOn === true) on.push(qsTr("均衡器"))
                if (framedoubler.preferences.micGate === true) on.push(qsTr("噪声门"))
                if (framedoubler.preferences.micCompressor === true) on.push(qsTr("压缩器"))
                return on.length > 0 ? on.join(" · ") : qsTr("저역 잡음 필터 · 이퀄라이저 · 노이즈 게이트 · 컴프레서")
            }
            VButton {
                objectName: "pro-mic-filters"
                text: qsTr("设置")
                ghost: true
                onClicked: framedoubler.navigate("micfilters")
            }
        }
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
