// SPDX-License-Identifier: GPL-3.0-only
import QtQuick

// One clipped line shared by radio captions and long place names. Length
// never affects panel geometry. Reduced motion uses static text slices.
Item {
    required property var panel
    id: ticker
    property string text: ""
    property string richText: ""
    property string textObjectName: ""
    property string resetKey: ""
    property font font
    property color color: ticker.panel.cInkPrimary
    property bool running: true
    property bool layoutSettled: !ticker.panel.layoutAnimating
    property real pixelsPerSecond: 42
    property int startPauseMs: 1200
    property int endPauseMs: 1800
    property real offset: 0
    property bool centerShortText: true
    property int pageIndex: 0
    property bool ready: false
    readonly property string singleLine: text.replace(/[\r\n]+/g, " ")
    readonly property real overflow: Math.max(0, Math.ceil(metrics.advanceWidth(singleLine))-width)
    readonly property bool motionAllowed: !ticker.panel.reducedMotion
    readonly property var pages: {
        // Scrolling never needs pagination. Avoid measuring every prefix
        // again on each intermediate width during a live resize.
        if (motionAllowed) return [singleLine]
        const out = [], chars = Array.from(singleLine)
        let line = ""
        for (const ch of chars) {
            if (line && metrics.advanceWidth(line+ch) > Math.max(1,width)) { out.push(line); line = "" }
            line += ch
        }
        if (line || !out.length) out.push(line)
        return out
    }
    FontMetrics { id: metrics; font: ticker.font }
    implicitHeight: Math.ceil(metrics.height)
    height: implicitHeight
    baselineOffset: tickerText.y + tickerText.baselineOffset
    clip: true
    Accessible.name: text
    function restart() {
        if (!ready) return
        scroll.stop(); offset = 0; pageIndex = 0
        if (running && visible && motionAllowed && layoutSettled && overflow > 0) scroll.start()
    }
    onTextChanged: Qt.callLater(restart)
    onResetKeyChanged: Qt.callLater(restart)
    onOverflowChanged: Qt.callLater(restart)
    onMotionAllowedChanged: restart()
    onRunningChanged: { if (running) restart(); else scroll.stop() }
    onLayoutSettledChanged: restart()
    onVisibleChanged: restart()
    Component.onCompleted: { ready = true; Qt.callLater(restart) }
    SequentialAnimation {
        id: scroll
        loops: Animation.Infinite
        PauseAnimation { duration: ticker.startPauseMs }
        NumberAnimation { target: ticker; property: "offset"; from: 0; to: ticker.overflow; duration: Math.max(1,Math.ceil(ticker.overflow/ticker.pixelsPerSecond*1000)); easing.type: Easing.Linear }
        PauseAnimation { duration: ticker.endPauseMs }
        PropertyAction { target: ticker; property: "offset"; value: 0 }
    }
    Timer {
        running: ticker.ready && ticker.running && ticker.visible && !ticker.motionAllowed && ticker.pages.length > 1
        repeat: true
        interval: Math.max(2000,ticker.pages[Math.min(ticker.pageIndex,ticker.pages.length-1)].length*200+800)
        onTriggered: ticker.pageIndex = (ticker.pageIndex+1)%ticker.pages.length
    }
    FdGameSubPoliceParts.HudText {
        panel: ticker.panel
        id: tickerText
        objectName: ticker.textObjectName
        readonly property rect inkBounds: metrics.tightBoundingRect(ticker.singleLine || "国")
        x: ticker.overflow > 0 ? -ticker.offset : ticker.centerShortText ? Math.max(0,(ticker.width-width)/2) : 0
        y: (ticker.height-inkBounds.height)/2-baselineOffset-inkBounds.y
        text: ticker.motionAllowed
            ? (ticker.richText.replace(/<br\s*\/?>/gi," ") || ticker.panel.escapeHtml(ticker.singleLine))
            : ticker.panel.escapeHtml(ticker.pages[Math.min(ticker.pageIndex,ticker.pages.length-1)])
        textFormat: Text.StyledText
        font: ticker.font
        color: ticker.color
        wrapMode: Text.NoWrap
    }
}
