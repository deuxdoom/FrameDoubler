// FrameDoubler title bar (assets/ui/ui-direction.md 1): symbol + wordmark, the current page name,
// a status pill and the window buttons. Drag moves the frameless window; a double click maximizes.
// Page names come from Main.qml: 홈, 간단 모드, 프로 모드, 파일 변환, 설정 (user decision 2026-11-27).
import QtQuick
import QtQuick.Window
import QtQuick.Controls

Rectangle {
    id: bar
    property string pageTitle: ""
    property string statusText: ""
    property color statusColor: Theme.t3
    property bool maximized: false
    signal requestMinimize()
    signal requestMaximize()
    signal requestClose()
    signal requestMove()

    height: 40
    color: Theme.bgOuter

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.stroke
    }

    DragHandler {
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: if (active) bar.requestMove()
    }
    TapHandler {
        gesturePolicy: TapHandler.DragThreshold
        onDoubleTapped: bar.requestMaximize()
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10
        Image {
            objectName: "fd-title-symbol"
            source: "fd-symbol.png"
            width: 22
            height: 22
            anchors.verticalCenter: parent.verticalCenter
            smooth: true
        }
        Image {
            objectName: "fd-title-wordmark"
            source: "fd-wordmark.svg"
            height: 13
            width: Math.round(height * Theme.wordmarkAspect)
            sourceSize.width: Math.ceil(width * Screen.devicePixelRatio)
            sourceSize.height: Math.ceil(height * Screen.devicePixelRatio)
            fillMode: Image.PreserveAspectFit
            anchors.verticalCenter: parent.verticalCenter
            smooth: true
        }
        Rectangle {
            width: 1
            height: 16
            color: Theme.stroke2
            anchors.verticalCenter: parent.verticalCenter
            visible: bar.pageTitle.length > 0
        }
        Text {
            objectName: "fd-title-page"
            text: bar.pageTitle
            color: Theme.t2
            font.family: Theme.fontUi
            font.pixelSize: 13
            font.weight: Font.DemiBold
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Rectangle {
        id: pill
        objectName: "fd-status-pill"
        visible: bar.statusText.length > 0
        anchors.right: windowButtons.left
        anchors.rightMargin: 10
        anchors.verticalCenter: parent.verticalCenter
        height: 24
        radius: 12
        width: pillRow.implicitWidth + 22
        color: Theme.card2
        Row {
            id: pillRow
            anchors.centerIn: parent
            spacing: 7
            Rectangle {
                width: 7
                height: 7
                radius: 3.5
                color: bar.statusColor
                anchors.verticalCenter: parent.verticalCenter
            }
            Text {
                text: bar.statusText
                color: Theme.t2
                font.family: Theme.fontUi
                font.pixelSize: 12
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    Row {
        id: windowButtons
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 1
        Repeater {
            model: [
                { id: "min", icon: "minus", tip: qsTr("최소화") },
                { id: "max", icon: bar.maximized ? "restore" : "maximize", tip: bar.maximized ? qsTr("이전 크기로") : qsTr("최대화") },
                { id: "close", icon: "x", tip: qsTr("닫기") }
            ]
            delegate: Rectangle {
                required property var modelData
                objectName: "fd-window-" + modelData.id
                width: 46
                height: parent.height
                color: hover.hovered ? (modelData.id === "close" ? "#C42B1C" : Theme.card3) : "transparent"
                VIcon {
                    anchors.centerIn: parent
                    name: modelData.icon
                    size: 14
                    color: hover.hovered && modelData.id === "close" ? "#FFFFFF" : Theme.t2
                }
                HoverHandler { id: hover }
                TapHandler {
                    onTapped: {
                        if (modelData.id === "min") bar.requestMinimize()
                        else if (modelData.id === "max") bar.requestMaximize()
                        else bar.requestClose()
                    }
                }
                ToolTip.visible: hover.hovered
                ToolTip.delay: 600
                ToolTip.text: modelData.tip
            }
        }
    }
}
