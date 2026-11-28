// 极简模式 (FrameDoubler: 간단 모드, user request 2026-11-27), rebuilt from the design (pages-a.js PAGES.min).
//
// The window snaps to the picture's aspect ratio (no letterbox bars) and only the console picture is
// on screen: FrameDoubler's title bar, navigation and status strip are hidden, and the page switch and
// window buttons rise from the bottom edge instead (FdDock.qml in Main.qml). FrameDoubler's cinema control
// pill is not shown in the window; fullscreen keeps its own control pill.
//
// The window resize itself is Main.qml's job (it owns the window); this page only reports the
// picture's aspect and draws the black stage behind the native video window.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

VPage {
    id: root
    property alias videoBackgroundHost: stage
    signal requestPage(string page)

    // cineIn (pages.css @keyframes cineIn): the stage opens from inset(12% 0 12% 0 round 8px) to
    // inset(0). The picture is a native window above this scene, so a QML clip would not touch it -
    // main.cpp reads this item and insets the video window's REGION instead (no resize, so no
    // swapchain churn). It carries the value only: invisible, 0x0, never drawn.
    Item {
        id: cineIn
        objectName: "videoInset"
        property real frac: 0
        visible: false
        width: 0
        height: 0
    }
    NumberAnimation {
        id: cineInAnim
        target: cineIn
        property: "frac"
        to: 0
        duration: Theme.d(800)
        easing.bezierCurve: Theme.springSoft
    }
    onEnter: { cineIn.frac = 0.12; cineInAnim.restart() }

    readonly property real pictureHeight: parent ? parent.height : 0

    // The picture: full width, the picture height, pure black behind the native video window.
    Rectangle {
        id: stage
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.pictureHeight
        radius: Theme.rWindow
        color: Theme.videoBlack
        clip: true

        // No capture card yet: a click on the empty picture opens the capture card dialog.
        Column {
            anchors.centerIn: parent
            visible: stageTap.enabled
            spacing: 8
            VIcon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: "video"
                size: 28
                color: Theme.t3
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("캡처 카드를 연결하세요")
                color: Theme.t2
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsH3
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("화면을 누르면 캡처 카드 연결 창이 열립니다")
                color: Theme.t3
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsBody
            }
        }
        TapHandler {
            id: stageTap
            objectName: "min-connect"
            enabled: !framedoubler.hasSource && framedoubler.liveOpeningText.length === 0
            onTapped: framedoubler.openCaptureDialog()
        }
        // A capture session that is still connecting: a pill in the middle of the (still black)
        // picture, cut out of the native video.
        Rectangle {
            objectName: "min-live-opening"
            readonly property bool videoCover: true
            property real coverRadius: height / 2
            visible: framedoubler.liveOpeningText.length > 0
            anchors.centerIn: parent
            width: openingRow.implicitWidth + 32
            height: 40
            radius: height / 2
            color: Theme.shade(22, 22, 26, 0.92)
            border.width: 1
            border.color: Theme.stroke2
            Row {
                id: openingRow
                anchors.centerIn: parent
                spacing: 10
                VSpinner { anchors.verticalCenter: parent.verticalCenter }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: framedoubler.liveOpeningText
                    color: Theme.t1
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                }
            }
        }
    }

    // Report the picture's aspect upward so the window can snap to it.
    onPictureHeightChanged: if (framedoubler.previewAspect > 0.2) root.requestAspect(framedoubler.previewAspect)
    signal requestAspect(real aspect)
    signal requestFullscreen()
}
