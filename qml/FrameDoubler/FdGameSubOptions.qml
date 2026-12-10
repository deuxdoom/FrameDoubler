import QtQuick

VGroup {
    id: group
    readonly property var captions: framedoubler.gameSub
    VRow {
        label: qsTr("게임 자막 강화(GTA 6)")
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
        label: qsTr("자막 스타일")
        VSeg {
            options: [{ id: "background", label: qsTr("검은 배경에 흰 글씨") }, { id: "outline", label: qsTr("외곽선") },
                { id: "shadow", label: qsTr("그림자") }]
            current: framedoubler.preferences.gameSubStyle || "background"
            onPicked: id => framedoubler.setPreference("gameSubStyle", id)
        }
    }
    VRow {
        label: qsTr("자막 크기")
        VSeg {
            options: [{ id: "0", label: qsTr("작게") }, { id: "1", label: qsTr("中") }, { id: "2", label: qsTr("크게") }]
            current: String(framedoubler.preferences.gameSubSize === undefined ? 1 : framedoubler.preferences.gameSubSize)
            onPicked: id => framedoubler.setPreference("gameSubSize", Number(id))
        }
    }
    VRow {
        label: qsTr("자막 위치")
        VSeg {
            options: [{ id: "top", label: qsTr("위") }, { id: "middle", label: qsTr("가운데") }, { id: "bottom", label: qsTr("아래") }]
            current: framedoubler.preferences.gameSubPosition ||
                (framedoubler.preferences.gameSubLayout === "center" ? "middle" : "bottom")
            onPicked: id => framedoubler.setPreference("gameSubPosition", id)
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
    VRow {
        label: qsTr("녹화와 스크린샷에 자막 포함")
        VSwitch {
            checked: framedoubler.preferences.captureSubtitles === true
            onToggled: framedoubler.setPreference("captureSubtitles", checked)
        }
    }
}
