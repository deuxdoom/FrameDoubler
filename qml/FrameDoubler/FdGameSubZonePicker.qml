import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "FdGameSubZones.js" as Zones

ColumnLayout {
    id: root
    objectName: "settings-gamesub-zones"
    property string channel: "police"
    readonly property real bottomSpace: Zones.bottomSpace(framedoubler.preferences)
    readonly property var areas: Zones.layout(bottomSpace)
    readonly property var bottomZone: Zones.find("bottomCenter", areas)
    readonly property var currentZones: Zones.preferred(framedoubler.preferences)
    readonly property var channelNames: ({
        police: qsTr("경찰 무전"), radio: qsTr("라디오와 팟캐스트"),
        npc: qsTr("주변 인물 대사"), music: qsTr("노래 가사")
    })
    readonly property var zoneNames: ({
        upperLeft: qsTr("왼쪽 상단"), upperCenter: qsTr("화면 상단"), upperRight: qsTr("오른쪽 상단"),
        middleLeft: qsTr("왼쪽 중앙"), middleCenter: qsTr("화면 중앙"), middleRight: qsTr("오른쪽 중앙"),
        bottomCenter: qsTr("화면 하단")
    })

    spacing: 8
    RowLayout {
        Text {
            text: qsTr("자막 위치")
            color: Theme.t1
            font.family: Theme.fontUi
            font.pixelSize: Theme.fsBody
            font.weight: Font.DemiBold
        }
        VHelp { topicId: "sub-zones" }
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: Zones.channels
            delegate: RowLayout {
                id: channelItem
                required property string modelData
                spacing: 2
                VButton {
                    objectName: "gamesub-zone-channel-" + channelItem.modelData
                    text: root.channelNames[channelItem.modelData]
                    primary: root.channel === channelItem.modelData
                    Accessible.checkable: true
                    Accessible.checked: primary
                    onClicked: root.channel = channelItem.modelData
                }
                VHelp {
                    topicId: channelItem.modelData === "music" ? "sub-lyrics" : "sub-" + channelItem.modelData
                    Accessible.name: root.channelNames[channelItem.modelData] + " · " + qsTr("帮助")
                }
            }
        }
    }
    Rectangle {
        id: preview
        objectName: "gamesub-zone-map"
        Layout.fillWidth: true
        Layout.maximumWidth: 580
        Layout.preferredHeight: width * 9 / 16
        radius: Theme.rCtl
        color: "#10141b"
        border.color: Theme.stroke2

        Rectangle {
            x: parent.width * .39; y: parent.height * .05
            width: parent.width * .22; height: 2
            color: Theme.stroke2
        }
        Rectangle {
            x: parent.width * .04; y: parent.height * .79
            width: parent.width * .15; height: parent.height * .15
            radius: 4; color: Theme.card2; border.color: Theme.stroke
        }
        Rectangle {
            x: parent.width * .84; y: parent.height * .86
            width: parent.width * .12; height: 2
            color: Theme.stroke2
        }
        Rectangle {
            objectName: "gamesub-native-subtitles"
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width * .56
            readonly property real lowerTop: root.bottomZone.y + root.bottomZone.offset
            y: parent.height * (root.bottomSpace < 0 ? .75 : 1 - root.bottomSpace)
            height: parent.height * (root.bottomSpace < 0 ? lowerTop - .76 : root.bottomSpace)
            visible: height > 0
            color: Theme.accentSoft
            Text {
                anchors.centerIn: parent
                text: qsTr("게임 자체 자막")
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsBody
                color: Theme.accent
                visible: parent.height > implicitHeight + 4
            }
        }
        Repeater {
            model: root.areas
            delegate: AbstractButton {
                id: zone
                required property var modelData
                readonly property bool selected: root.currentZones[root.channel] === modelData.id
                objectName: "gamesub-zone-" + modelData.id
                readonly property real offset: modelData.offset ?? 0
                x: preview.width * modelData.x; y: preview.height * (modelData.y + offset)
                width: preview.width * modelData.w; height: preview.height * (modelData.h - offset)
                text: root.zoneNames[modelData.id]
                focusPolicy: Qt.StrongFocus
                hoverEnabled: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: text
                Accessible.checked: selected
                onClicked: framedoubler.setPreference(Zones.keys[root.channel], modelData.id)
                background: Rectangle {
                    radius: 5
                    color: zone.selected ? Theme.accentSoft : zone.hovered ? Theme.card3 : Theme.card2
                    border.width: zone.selected || zone.visualFocus ? 2 : 1
                    border.color: zone.selected || zone.visualFocus ? Theme.accent : Theme.stroke2
                }
                contentItem: Text {
                    text: zone.text
                    color: zone.selected ? Theme.t1 : Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                    minimumPixelSize: 9
                    fontSizeMode: Text.Fit
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                ToolTip.visible: hovered && contentItem.truncated
                ToolTip.text: text
            }
        }
    }
    Text {
        Layout.fillWidth: true
        text: qsTr("채널을 고른 뒤 구역을 누르세요. HUD 보호 영역이나 다른 자막과 겹치면 빈 구역에 표시합니다.")
        color: Theme.t2
        font.family: Theme.fontUi
        font.pixelSize: Theme.fsBody
        wrapMode: Text.WordWrap
    }
}
