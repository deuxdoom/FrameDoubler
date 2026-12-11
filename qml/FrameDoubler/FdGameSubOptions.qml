import QtQuick

VGroup {
    id: group
    readonly property var captions: framedoubler.gameSub
    VRow {
        label: qsTr("게임 자막 강화")
        hint: group.captions.status || (group.captions.available ? "Shift+F7" : qsTr("공통 런타임과 자막 자료를 설치하세요."))
        helpTopic: "gamesub"
        VSwitch {
            objectName: "settings-gamesub-enabled"
            enabled: group.captions.available
            checked: group.captions.enabled
            onToggled: group.captions.enabled = checked
        }
    }
    VRow {
        label: qsTr("자막 표시")
        VSeg {
            options: [{ id: "translated", label: qsTr("한국어") }, { id: "original", label: qsTr("원문만") },
                { id: "both", label: qsTr("두 언어") }]
            current: framedoubler.preferences.gameSubDisplay || "translated"
            onPicked: id => framedoubler.setPreference("gameSubDisplay", id)
        }
    }
    VRow {
        label: qsTr("자막 배치")
        VSeg {
            options: [{ id: "channels", label: qsTr("채널별") }, { id: "center", label: qsTr("중앙에 모아 보기") }]
            current: framedoubler.preferences.gameSubLayout || "channels"
            onPicked: id => framedoubler.setPreference("gameSubLayout", id)
        }
    }
    VRow {
        label: qsTr("자막 동기 오프셋")
        hint: (framedoubler.preferences.gameSubOffset || 0) + " ms · " + qsTr("양수는 자막을 앞당깁니다.")
        VSlider {
            from: -5000; to: 5000; stepSize: 50
            live: false
            value: framedoubler.preferences.gameSubOffset || 0
            onMoved: value => framedoubler.setPreference("gameSubOffset", Math.round(value))
        }
    }
    Repeater {
        model: [{key: "gameSubRadio", label: qsTr("라디오와 팟캐스트")}, {key: "gameSubMusic", label: qsTr("노래 가사")},
                {key: "gameSubNpc", label: qsTr("주변 인물 대사")}, {key: "gameSubPolice", label: qsTr("경찰 무전")}]
        delegate: VRow {
            id: channelRow
            required property var modelData
            label: modelData.label
            VSwitch {
                checked: framedoubler.preferences[channelRow.modelData.key] !== false
                onToggled: framedoubler.setPreference(channelRow.modelData.key, checked)
            }
        }
    }
    VRow {
        label: qsTr("주변 인물 대사 보완")
        hint: "Shift+F8"
        VSwitch {
            checked: framedoubler.preferences.gameSubNpcCompletion === true
            onToggled: framedoubler.setPreference("gameSubNpcCompletion", checked)
        }
    }
}
