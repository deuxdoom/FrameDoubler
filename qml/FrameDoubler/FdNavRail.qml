import QtQuick
import QtQuick.Controls

Rectangle {
    id: rail
    property string current: "pro"
    property var topItems: [
        { id: "home", icon: "home", label: qsTr("홈") },
        { id: "min", icon: "tv", label: qsTr("간단 모드") },
        { id: "pro", icon: "sliders", label: qsTr("프로 모드") },
        { id: "exp", icon: "film", label: qsTr("파일 변환") }
    ]
    property var bottomItems: [
        { id: "help", icon: "info", label: qsTr("도움말") },
        { id: "set", icon: "settings", label: qsTr("설정") }
    ]
    signal requestPage(string id)
    signal requestHelp()

    width: 68
    color: Theme.bgOuter

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.stroke
    }

    component RailButton: Item {
        id: button
        required property var modelData
        readonly property bool on: rail.current === modelData.id
        objectName: "fd-rail-" + modelData.id
        width: 56
        height: 54
        Rectangle {
            anchors.fill: parent
            radius: 10
            color: button.on ? Theme.card2 : hover.hovered ? Theme.card : "transparent"
        }
        Rectangle {
            visible: button.on
            x: -6
            y: 12
            width: 3
            height: parent.height - 24
            radius: 1.5
            color: Theme.accent
        }
        Column {
            anchors.centerIn: parent
            spacing: 4
            VIcon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: button.modelData.icon
                size: 18
                opacity: button.on || hover.hovered ? 1 : 0.78
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                width: rail.width - 6
                text: button.modelData.label
                color: button.on ? Theme.t1 : Theme.t3
                font.family: Theme.fontUi
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }
        }
        HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
        TapHandler {
            onTapped: button.modelData.id === "help" ? rail.requestHelp() : rail.requestPage(button.modelData.id)
        }
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 10
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 4
        Repeater { model: rail.topItems; delegate: RailButton {} }
    }
    Column {
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 10
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 4
        Repeater { model: rail.bottomItems; delegate: RailButton {} }
    }
}
