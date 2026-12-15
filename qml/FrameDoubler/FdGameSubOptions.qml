import QtQuick
import QtQuick.Layouts

VGroup {
    id: group
    readonly property var captions: framedoubler.gameSub
    readonly property bool grouped: framedoubler.preferences.gameSubLayout === "center"
    VRow {
        label: qsTr("GTA 6 게임 자막")
        hint: group.captions.status || (group.captions.available
            ? qsTr("라디오·팟캐스트, 가사, 주변 인물 대사, 경찰 무전을 표시합니다.") + " (Shift+F7)"
            : qsTr("아래에서 GTA 6 자막 자료를 설치하세요."))
        hintColor: group.captions.available ? Theme.t3 : Theme.warn
        helpTopic: "gamesub"
        VSwitch {
            objectName: "settings-gamesub-enabled"
            enabled: group.captions.available
            checked: group.captions.enabled
            onToggled: group.captions.enabled = checked
        }
    }
    VRow {
        label: qsTr("대사 언어")
        helpTopic: "sub-display"
        VSeg {
            options: [{ id: "translated", label: qsTr("한국어") }, { id: "original", label: qsTr("원문만") },
                { id: "both", label: qsTr("두 언어") }]
            current: framedoubler.preferences.gameSubDisplay || "translated"
            onPicked: id => framedoubler.setPreference("gameSubDisplay", id)
        }
    }
    VRow {
        label: qsTr("GTA 6 자막 배치")
        helpTopic: "sub-layout"
        hint: group.grouped ? qsTr("모든 자막을 영상의 가로 중앙에 모읍니다.") : ""
        hintBelow: true
        VSeg {
            objectName: "settings-gamesub-layout"
            options: [{ id: "channels", label: qsTr("채널별") }, { id: "center", label: qsTr("한곳에 모아 보기") }]
            current: framedoubler.preferences.gameSubLayout || "channels"
            onPicked: id => framedoubler.setPreference("gameSubLayout", id)
        }
    }
    Loader {
        active: !group.grouped
        visible: active
        Layout.fillWidth: true
        Layout.maximumWidth: 620
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 8
        Layout.bottomMargin: 10
        sourceComponent: FdGameSubZonePicker {}
    }
    VRow {
        visible: group.grouped
        label: qsTr("모아 본 자막 높이")
        helpTopic: "sub-height"
        VSeg {
            objectName: "settings-gamesub-position"
            options: [{ id: "top", label: qsTr("화면 상단") }, { id: "middle", label: qsTr("화면 중앙") },
                { id: "bottom", label: qsTr("화면 하단") }]
            current: framedoubler.preferences.gameSubGroupedPosition ?? framedoubler.preferences.gameSubPosition ?? "middle"
            onPicked: id => framedoubler.setPreference("gameSubGroupedPosition", id)
        }
    }
    VRow {
        label: qsTr("자막 동기 오프셋")
        helpTopic: "sub-offset"
        hint: (framedoubler.preferences.gameSubOffset || 0) + " ms · " + qsTr("양수는 자막을 앞당깁니다.")
        VSlider {
            from: -5000; to: 5000; stepSize: 50
            live: false
            value: framedoubler.preferences.gameSubOffset || 0
            onMoved: value => framedoubler.setPreference("gameSubOffset", Math.round(value))
        }
    }
    Repeater {
        model: [{ key: "gameSubShowPolice", label: qsTr("경찰 무전"), topic: "sub-police" },
                { key: "gameSubShowRadio", label: qsTr("라디오와 팟캐스트"), topic: "sub-radio" },
                { key: "gameSubShowNpc", label: qsTr("주변 인물 대사"), topic: "sub-npc" }]
        delegate: VRow {
            required property var modelData
            id: channel
            label: modelData.label
            helpTopic: modelData.topic
            VSwitch {
                checked: framedoubler.preferences[channel.modelData.key] !== false
                onToggled: framedoubler.setPreference(channel.modelData.key, checked)
            }
        }
    }
    VRow {
        label: qsTr("주변 인물 대사 보완")
        helpTopic: "sub-completion"
        hint: qsTr("주변 인물 대사의 인식 방식을 바꿉니다.") + " (Shift+F8)"
        VSwitch {
            checked: framedoubler.preferences.gameSubNpcCompletion === true
            onToggled: framedoubler.setPreference("gameSubNpcCompletion", checked)
        }
    }
    VRow {
        label: qsTr("노래 가사")
        helpTopic: "sub-lyrics"
        Row {
            spacing: 12
            VSeg {
                objectName: "settings-gamesub-music-display"
                enabled: musicSwitch.checked
                opacity: enabled ? 1 : .65
                options: [{ id: "translated", label: qsTr("한국어") }, { id: "original", label: qsTr("원어(영어)") },
                    { id: "both", label: qsTr("두 언어") }]
                current: framedoubler.preferences.gameSubMusicDisplay || "translated"
                onPicked: id => framedoubler.setPreference("gameSubMusicDisplay", id)
            }
            VSwitch {
                id: musicSwitch
                objectName: "settings-gamesub-music"
                anchors.verticalCenter: parent.verticalCenter
                checked: framedoubler.preferences.gameSubShowMusic !== false
                onToggled: checked => framedoubler.setPreference("gameSubShowMusic", checked)
            }
        }
    }
}
