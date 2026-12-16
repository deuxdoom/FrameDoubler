// 专业模式 · 列表视图, rebuilt from the design (pages-pro.js + pages.css .pro).
//
// The design's grid: 1fr | 440px columns, rows auto | 1fr | auto, gap 10,
// padding 14. The inspector spans rows 2-3 on the right; the three meters sit
// under the video with room for the active rate-policy explanation.
//
// The chain order is fixed (SR → NR layers → protect → HDR → 补帧) and is NOT
// reorderable here: the user's reason was that dragging breaks the pipeline for
// beginners. Node mode is where free arrangement lives, and it is a separate page
// reached through the view toggle (which confirms first, per the design).
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Basic as Basic
import QtQuick.Layouts
import "EffectSupport.js" as Support
import QtQuick.Shapes
import QtQuick.Effects

VPage {
    id: root
    signal requestPage(string page)
    signal requestDialog(string key)
    signal requestFullscreen()
    // Fullscreen quick-adjust (Home, Main.qml): only the inspector is shown, moved
    // to the left of the picture, cut out of the native video window.
    property bool overlay: false
    property bool onboardingActive: false
    function saveOnboardingView() {
        return { tab: tab, scroll: inspFlick.contentY, fgOpen: fgCard.open }
    }
    function restoreOnboardingView(view) {
        fgCard.open = view.fgOpen
        tab = view.tab
        inspFlick.contentY = view.scroll
    }
    function showOnboardingStep(step) {
        const changedTab = tab !== step.tab
        tab = step.tab
        if (step.target === "fg" || step.target === "dedup") fgCard.open = true
        if (changedTab || step.target === "fg") inspFlick.contentY = inspFlick.originY
    }
    function onboardingTarget(key) {
        if (key === "capture") return { item: sourceBtn }
        if (key === "fg") return { item: insp }
        if (key === "timing") return { item: meters }
        const items = { "sr": srCard.headerItem, "nr": nrStage.headerItem,
                        "hdr": hdrCard.headerItem, "dedup": dedupRow }
        return { item: items[key], viewport: inspFlick }
    }
    readonly property bool hdrMeterObserved: visible && tab === "display" && displayCol.hdrMeterObserved
    onHdrMeterObservedChanged: framedoubler.observeHdrCoverage(hdrMeterObserved)
    function overlayContains(x, y) {
        const hit = item => x >= item.x && x <= item.x + item.width && y >= item.y && y <= item.y + item.height
        return overlay && hit(insp)
    }
    // Leaving the page (or switching to the node editor) disarms region drawing;
    // showing it replays the GPU bars' staggered entrance (M27).
    onVisibleChanged: {
        if (!visible && !onboardingActive && framedoubler.protectionDrawShape.length > 0) framedoubler.beginProtectionDraw("")
        if (visible) armBars()
    }

    // M27 .bar u: width 0 -> value over .8s --spring-soft, bar i starting at
    // 120 + i*60 ms after the page shows; later readings move without the delay.
    property bool barsArmed: false
    property bool barsSettled: false
    function armBars() { barsSettled = false; barsArmed = false; barsArmTimer.restart() }
    Timer { id: barsArmTimer; interval: 16; onTriggered: { root.barsArmed = true; barsSettleTimer.restart() } }
    Timer { id: barsSettleTimer; interval: 1600; onTriggered: root.barsSettled = true }
    Component.onCompleted: armBars()

    // M31: switching tabs redraws the tab's cards one after another
    // (pages-pro.js render(true): 460 ms, i*30 ms, y 10).
    Component { id: staggerComp; VRise.Stagger {} }
    function stagger(col, step, span, dy) {
        if (Theme.reduced || onboardingActive || !col) return
        let i = 0
        for (let k = 0; k < col.children.length; ++k) {
            const c = col.children[k]
            if (!c.visible || c.motionDy === undefined) continue
            staggerComp.createObject(root, { target: c, delay: i * step, span: span, dy: dy }).start()
            ++i
        }
    }
    onTabChanged: Qt.callLater(() => stagger(tab === "fav" ? null : tab === "quality" ? qualityCol : tab === "fg" ? fgCol
                                           : tab === "color" ? colourPanel.sectionColumn
                                           : tab === "audio" ? audioCol : displayCol, 30, 460, 10))

    // M30: the NR layer card that was just added pops in; the number is reset
    // shortly after so a later rebuild of the list does not pop it again.
    property int popLayer: -1
    property int popBeauty: -1
    Timer { id: popReset; interval: 900; onTriggered: { root.popLayer = -1; root.popBeauty = -1 } }
    function markPop(number) { popLayer = number; popReset.restart() }
    function markBeautyPop(number) { popBeauty = number; popReset.restart() }

    // Design's st.tab: quality / fg / color / audio / display, and fav (favourites).
    property string tab: "fav"
    // Favourites: the stars live in preference proFavorites; the
    // fav tab shows only starred cards and rows. Saved selections take precedence.
    Binding {
        target: FdFavorites; property: "text"
        value: framedoubler.preferences.proFavorites === undefined ? "fg.backend,fg.multiplier,fg.dedup,fg.vfg-quality,fg.vfg-engine,fg.nvidia-low-latency,quality.nr,quality.sr"
             : String(framedoubler.preferences.proFavorites)
    }
    Binding { target: FdFavorites; property: "filtering"; value: root.tab === "fav" }
    Connections { target: FdFavorites; function onSaveRequested(text) { framedoubler.setPreference("proFavorites", text) } }
    function favBlock(id) { return root.tab === "fav" && FdFavorites.anyIn(id) }
    property int selectedEffect: -1
    // 处理顺序 "点击定位": switch to the chip's tab, open its card and scroll
    // the inspector so the card sits at the top.
    function locateNode(chip) {
        selectedEffect = chip.index
        let target = ""
        if (chip.type === "dedup") { tab = "fg"; target = "list-dedup-enabled" }
        else if (chip.type === "frame-generation") { tab = "fg"; target = "list-fg-group" }
        else if (chip.type === "color") { tab = "color"; target = "" }
        else {
            tab = "quality"
            if (chip.type === "sr") target = "list-sr"
            else if (chip.type === "aa") target = "list-anti-alias"
            else if (chip.type === "video-denoise") target = "list-video-denoise"
            else if (chip.type === "video-hdr") target = "list-video-hdr"
            else if (chip.type === "protection") { nrStage.open = true; target = "list-global-protection" }
            else if (chip.type === "beauty") {
                beautyStage.open = true
                let ordinal = 0
                for (const n of framedoubler.chain) { if (n.type === "beauty") ++ordinal; if (n.index === chip.index) break }
                target = "beauty-card-" + ordinal
            }
            else if (chip.type === "nr") {
                nrStage.open = true
                let ordinal = 0
                for (const n of framedoubler.chain) { if (n.type === "nr") ++ordinal; if (n.index === chip.index) break }
                target = "nr-card-" + ordinal
            }
        }
        Qt.callLater(() => {
            const find = item => {
                if (!item) return null
                if (target.length > 0 && item.objectName === target) return item
                for (let i = 0; i < item.children.length; ++i) { const r = find(item.children[i]); if (r) return r }
                return null
            }
            const card = target.length > 0 ? find(body) : null
            if (card && card.open !== undefined) card.open = true
            if (card && card.flash !== undefined) card.flash()
            const y = card ? card.mapToItem(body, 0, 0).y - 4 : 0
            inspFlick.contentY = Math.max(0, Math.min(y, Math.max(0, inspFlick.contentHeight - inspFlick.height)))
        })
    }
    // Help → 기능 위치 열기: open the cards above a control, scroll to it and mark its row.
    function revealControl(name) { revealTimer.target = name; revealTimer.pass = 0; revealTimer.waits = 0; revealTimer.restart() }
    Timer {
        id: revealTimer
        property string target: ""
        property int pass: 0
        property int waits: 0
        property real settledHeight: -1
        interval: 50
        // The page shows 150 ms after the switch (Main.qml showTimer).
        onTriggered: {
            if (!root.current && waits++ < 40) { restart(); return }
            root.revealStep(target, pass++)
        }
    }
    function revealStep(name, pass) {
        const find = item => {
            if (!item) return null
            if (item.objectName === name) return item
            for (let i = 0; i < item.children.length; ++i) { const r = find(item.children[i]); if (r) return r }
            return null
        }
        const control = find(body)
        let item = control
        while (item && item !== body && item.hasHelp === undefined && item.flash === undefined) item = item.parent
        if (!item || item === body) return
        if (pass === 0)
            for (let p = item; p && p !== body; p = p.parent) if (p.flash !== undefined && p.open === false) p.open = true
        // Cards grow with a spring after a page or tab switch; scroll once the height holds still.
        if (pass < 3 || (body.implicitHeight !== revealTimer.settledHeight && pass < 30)) {
            revealTimer.settledHeight = body.implicitHeight
            revealTimer.restart()
            return
        }
        // A row hidden for the current method or GPU points at its card instead.
        while (item && item !== body && !(item.visible && item.height > 0)) {
            item = item.parent
            while (item && item !== body && item.flash === undefined) item = item.parent
        }
        if (!item || item === body) return
        const y = item.mapToItem(body, 0, 0).y - (item.hasHelp !== undefined ? 48 : 4)
        inspFlick.contentY = Math.max(0, Math.min(y, Math.max(0, inspFlick.contentHeight - inspFlick.height)))
        if (item.hasHelp === undefined) { item.flash(); return }
        revealMark.createObject(item)
        if (control.activeFocusOnTab && control.visible && control.enabled) control.forceActiveFocus(Qt.OtherFocusReason)
    }
    Component {
        id: revealMark
        Rectangle {
            id: mark
            objectName: "pro-reveal-mark"
            property real level: 0
            anchors.fill: parent
            anchors.margins: -4
            z: 20
            radius: 8
            color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.10)
            border.width: 2
            border.color: Theme.accent
            opacity: level
            // Like VAccordion.flash(): the hold stays with reduced motion.
            SequentialAnimation {
                running: true
                NumberAnimation { target: mark; property: "level"; to: 1; duration: Theme.d(160) }
                PauseAnimation { duration: 1400 }
                NumberAnimation { target: mark; property: "level"; to: 0; duration: Theme.d(520) }
                ScriptAction { script: mark.destroy() }
            }
        }
    }
    onSelectedEffectChanged: {
        framedoubler.selectedNrLayer = selectedEffect
        framedoubler.selectedColourLayer = selectedEffect
    }

    // The NR layer card wraps the shared editor (NrLayerEditor.qml).
    // 显示同步 and 输出上限 (1.4.4 PresentationSettings), shared by the list 补帧
    // page and the node editor's output box (ProPage.PresentationRows).
    component PresentationRows: ProPresentationRows {}    // A performance orb: a ring filled to `fraction` (green under 70 %, amber
    // under 100 %, red above), the value in the middle, the label under it.
    // Shared with the node page as ProPage.PerfOrb.
    component PerfOrb: ProPerfOrb {}
    // The three orbs every performance readout shows: total processing time
    // against the source frame budget, GPU utilization, and whether the output
    // keeps up with its target rate.
    component PerfOrbs: ProPerfOrbs {}
    // The status light: 1.4.4's 当前状态 (正常 / 补帧调度降档 / 输出未达标 /
    // 输入帧率不足 …) as a glowing strip with the detail beside it.
    component StatusLight: ProStatusLight {}

    component StatusSummary: ProStatusSummary {}

    component NrLayerCard: VAccordion {
        id: card
        required property var layerData
        property int layerNumber: 1
        property int layerCount: 1
        property bool nrFirst: false
        signal edited(int nodeIndex, string key, double amount)
        signal enabledEdited(int nodeIndex, bool enabled)
        signal duplicateRequested(int nodeIndex)
        signal removeRequested(int nodeIndex)
        signal orderEdited(bool enabled)
        objectName: "nr-card-" + layerNumber
        Layout.fillWidth: true
        glyph: "wand"; hue: Theme.accent
        compactHeader: true
        popIn: layerNumber === root.popLayer
        title: qsTr("NR 层 ") + layerNumber
        // .lnum: the layer number where a stage card has its icon.
        headerLeadingActions: Rectangle {
            implicitWidth: 22; implicitHeight: 22; radius: 7
            color: Qt.rgba(1, 138 / 255, 61 / 255, 0.16)
            Text {
                anchors.centerIn: parent
                text: card.layerNumber
                color: Theme.accent
                font.family: Theme.fontUi; font.pixelSize: 11
                font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
            }
        }
        headerActions: VButton {
            objectName: "nr-card-more-" + card.layerNumber
            icon: true; ghost: true; iconName: "dup"
            implicitWidth: 26; implicitHeight: 26
            tip: qsTr("复制 · 恢复默认 · 删除")
            onClicked: { nrLayerMenu.layer = card; nrLayerMenu.openAt(this, "down") }
        }
        // This layer's own GPU time (list mode keys a node by its index + 2).
        readonly property var timing: framedoubler.nodeTimings[String(layerData.index + 2)] || ({})
        readonly property string timingText: timing.state === "measured" ? timing.ms.toFixed(2) + " ms"
                                           : timing.state === "pending" ? qsTr("等待样本")
                                           : timing.state === "failed" ? qsTr("启用失败") : ""
        summary: nrEditor.sizeLabel + qsTr(" · 强度 ") + layerData.intensity.toFixed(2)
                 + (layerData.enabled ? (timingText.length > 0 ? " · " + timingText : "") : qsTr(" · 已旁路"))
        on: layerData.enabled
        onToggled: on => enabledEdited(layerData.index, on)
        NrLayerEditor {
            id: nrEditor
            Layout.fillWidth: true
            layerData: card.layerData
            layerCount: card.layerCount
            nrFirst: card.nrFirst
            onEdited: (i, k, v) => card.edited(i, k, v)
            onDuplicateRequested: i => card.duplicateRequested(i)
            onRemoveRequested: i => card.removeRequested(i)
            onOrderEdited: e => card.orderEdited(e)
        }
    }

    // A beauty layer: the shared editor (BeautyEditor.qml) under a numbered header.
    component BeautyLayerCard: VAccordion {
        id: card
        required property var layerData
        property int layerNumber: 1
        objectName: "beauty-card-" + layerNumber
        Layout.fillWidth: true
        glyph: "heart"; hue: "#FF8FBF"
        compactHeader: true
        popIn: layerNumber === root.popBeauty
        title: qsTr("美颜层 ") + layerNumber
        headerLeadingActions: Rectangle {
            implicitWidth: 22; implicitHeight: 22; radius: 7
            color: Qt.rgba(1, 143 / 255, 191 / 255, 0.16)
            Text {
                anchors.centerIn: parent
                text: card.layerNumber
                color: "#FF8FBF"
                font.family: Theme.fontUi; font.pixelSize: 11
                font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
            }
        }
        headerActions: RowLayout {
            spacing: 2
            VButton {
                objectName: "beauty-card-more-" + card.layerNumber
                icon: true; ghost: true; iconName: "dup"
                implicitWidth: 26; implicitHeight: 26
                tip: qsTr("复制 · 移动 · 恢复默认 · 删除")
                onClicked: { beautyLayerMenu.layer = card; beautyLayerMenu.openAt(this, "down") }
            }
            VButton {
                objectName: "beauty-card-delete-" + card.layerNumber
                icon: true; ghost: true; iconName: "trash"
                implicitWidth: 26; implicitHeight: 26
                tip: qsTr("删除这一层")
                onClicked: framedoubler.removeEffect(card.layerData.index)
            }
        }
        readonly property var timing: framedoubler.nodeTimings[String(layerData.index + 2)] || ({})
        readonly property string timingText: timing.state === "measured" ? timing.ms.toFixed(2) + " ms"
                                           : timing.state === "pending" ? qsTr("等待样本") : ""
        summary: layerData.summary + (layerData.enabled && timingText.length > 0 ? " · " + timingText : "")
        on: layerData.enabled
        onToggled: on => framedoubler.setBeautyParameterAt(layerData.index, "enabled", on ? 1 : 0)
        BeautyEditor {
            Layout.fillWidth: true
            namePrefix: "list-beauty-" + card.layerNumber
            params: card.layerData
            showDetection: false
            onEdited: (key, amount) => framedoubler.setBeautyParameterAt(card.layerData.index, key, amount)
            onPresetPicked: preset => framedoubler.applyBeautyPreset(card.layerData.index, preset)
        }
    }

    // .addlayer: the dashed button at the bottom of a layered stage (NR, beauty).
    component AddLayerButton: ProAddLayerButton {}

    // Source and output belong together; the transport stays clear for seeking.
    Item {
        id: head
        objectName: "pro-header"
        visible: !root.overlay
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 14
        readonly property bool compactActions: width < 850
        readonly property bool compact: width < 972 || width - headActions.implicitWidth < 320
        height: compact ? 72 : 32

        RowLayout {
            id: sourceInfo
            objectName: "pro-source-info"
            anchors.left: parent.left
            anchors.top: parent.top
            width: head.compact ? head.width : Math.max(0, head.width - actionViewport.width - 16)
            height: 32
            spacing: 8
            readonly property real loadingSpace: sourceLoading.visible ? sourceLoading.implicitWidth + spacing : 0
            readonly property real sourceNameSpace: width - 74 - loadingSpace
                - (outputTag.visible ? outputTag.implicitWidth + spacing : 0)

            // pages-pro.js data-srcbtn: what is playing, with a chevron for the menu.
            VButton {
                id: sourceBtn
                objectName: "pro-source-button"
                iconName: framedoubler.sourceKind === "file" ? "film" : "video"
                text: framedoubler.sourceTitle.length > 0 ? framedoubler.sourceTitle : qsTr("片源")
                tip: text
                maxTextWidth: Math.max(32, Math.min(260, sourceInfo.sourceNameSpace))
                trailingIcon: "down"
                onClicked: sourceMenu.openAt(this, "down")
            }
            Item {
                id: sourceLoading
                objectName: "pro-source-loading"
                visible: framedoubler.openingSource === true || framedoubler.captureEnhancementLoading === true
                Layout.alignment: Qt.AlignVCenter
                implicitWidth: Math.max(68, Math.min(144, loadingLabel.implicitWidth, sourceInfo.width * 0.36))
                implicitHeight: loadingLabel.implicitHeight + 3 + loadingProgress.height

                Text {
                    id: loadingLabel
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    text: framedoubler.captureEnhancementLoading === true ? qsTr("正在准备增强") : qsTr("正在打开")
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }

                Basic.ProgressBar {
                    id: loadingProgress
                    objectName: "pro-source-loading-progress"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 4
                    padding: 0
                    indeterminate: true
                    Accessible.name: loadingLabel.text
                    background: Rectangle { radius: 2; color: Theme.stroke2 }
                    contentItem: Item {
                        clip: true
                        Rectangle {
                            width: parent.width * 0.42
                            height: parent.height
                            radius: 2
                            color: Theme.accent
                            x: Theme.reduced ? (parent.width - width) / 2
                                             : travel * (parent.width + width) - width
                            property real travel: 0
                            NumberAnimation on travel {
                                from: 0; to: 1
                                duration: 1450
                                loops: Animation.Infinite
                                running: loadingProgress.visible && !Theme.reduced
                            }
                        }
                    }
                }
                ToolTip.visible: loadingHover.hovered && loadingLabel.truncated
                ToolTip.text: loadingLabel.text
                HoverHandler { id: loadingHover }
            }
            VTag {
                id: outputTag
                objectName: "pro-output-summary"
                visible: framedoubler.outputSummary.length > 0
                    && (!sourceLoading.visible || sourceInfo.width >= 100 + sourceInfo.spacing * 4
                        + sourceLoading.implicitWidth + implicitWidth)
                text: qsTr("输出 ") + framedoubler.outputSummary.replace("x", "×")
            }
            Item { Layout.fillWidth: true }
        }

        Flickable {
            id: actionViewport
            objectName: "pro-header-actions"
            anchors.right: parent.right
            y: head.compact ? 40 : 0
            width: Math.min(head.width, headActions.implicitWidth)
            height: 32
            contentWidth: headActions.implicitWidth
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            interactive: contentWidth > width
            boundsBehavior: Flickable.StopAtBounds
            clip: interactive
            ScrollBar.horizontal: VScrollBar { }
        }
        RowLayout {
            id: headActions
            parent: actionViewport.contentItem
            width: implicitWidth
            height: actionViewport.height
            spacing: 8

            VButton {
                id: screenshotButton
                objectName: "pro-screenshot"
                iconName: "camera"
                text: head.compactActions ? "" : qsTr("截图")
                icon: head.compactActions
                tip: qsTr("截图")
                Accessible.name: screenshotButton.tip
                onClicked: framedoubler.takeScreenshot()
            }
            Basic.Button {
                id: cameraToggle
                objectName: "pro-virtual-camera-toggle"
                readonly property var camera: framedoubler.virtualCameraState || ({})
                readonly property bool sending: camera.active === true
                readonly property string statusText: !sending ? qsTr("꺼짐")
                    : camera.consumerFps ? qsTr("已连接") + " · " + Math.min(camera.consumerFps, framedoubler.preferences.virtualCameraFps || camera.consumerFps) + " fps" : qsTr("待机")
                text: qsTr("虚拟摄像机")
                implicitWidth: head.compactActions ? Theme.ctlHeight : Math.min(cameraLabel.implicitWidth, 116) + 47
                implicitHeight: Theme.ctlHeight
                padding: 0
                hoverEnabled: true
                Accessible.name: text
                Accessible.description: statusText
                Accessible.checkable: true
                Accessible.checked: sending
                ToolTip.visible: hovered
                ToolTip.delay: 500
                ToolTip.text: text + " · " + statusText
                onClicked: framedoubler.setVirtualCameraEnabled(!sending)
                background: Rectangle {
                    radius: Theme.rCtl
                    color: cameraToggle.sending ? Theme.okGlow : cameraToggle.hovered ? Theme.card3 : Theme.card2
                    border.color: Theme.stroke2
                }
                contentItem: Item {
                    Row {
                        anchors.centerIn: parent
                        spacing: 7
                        VIcon {
                            anchors.verticalCenter: parent.verticalCenter
                            name: "video"
                            color: cameraToggle.sending ? Theme.ok : defaultColor
                            Rectangle {
                                visible: cameraToggle.sending
                                width: 7; height: 7; radius: 4
                                x: parent.width - 5; y: -1
                                color: Theme.ok
                                border.color: Theme.card2
                            }
                        }
                        Text {
                            id: cameraLabel
                            visible: !head.compactActions
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.min(implicitWidth, 116)
                            text: cameraToggle.text
                            elide: Text.ElideRight
                            font.family: Theme.fontUi
                            font.weight: Font.Medium
                            font.pixelSize: Theme.fsBody
                            color: cameraToggle.sending ? Theme.ok : Theme.t1
                        }
                    }
                    Rectangle {
                        visible: cameraToggle.visualFocus
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 3
                        width: parent.width - 16; height: 1
                        color: Theme.t2
                    }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }
            // Recording: the red dot pulses while the file is open, and a
            // three second countdown runs before the engine is asked to open
            // it. The countdown is an interface animation; the file itself is
            // owned by the engine. The header row is a layout, so this control
            // uses Layout.alignment instead of anchors.
            Rectangle {
                id: recordControl
                objectName: "pro-record-control"
                Accessible.role: Accessible.Button
                Accessible.name: recordLabel.text
                Accessible.onPressAction: if (recordMouse.enabled) recordMouse.toggleRecording()
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredWidth: recordRow.implicitWidth + 24
                Layout.preferredHeight: Theme.ctlHeight
                implicitWidth: recordRow.implicitWidth + 24
                implicitHeight: Theme.ctlHeight
                radius: Theme.rCtl
                color: recordMouse.containsMouse ? Theme.card3 : Theme.card2
                border.width: 1
                border.color: (framedoubler.recording || recordControl.countdown > 0) ? Theme.err : Theme.stroke2
                property int countdown: 0
                // Elapsed recording time, m:ss (h:mm:ss after an hour).
                readonly property string elapsed: {
                    const total = Math.max(0, Math.floor((framedoubler.recordingState && framedoubler.recordingState.seconds) || 0))
                    const h = Math.floor(total / 3600), m = Math.floor(total / 60) % 60, s = total % 60
                    const two = n => (n < 10 ? "0" : "") + n
                    return h > 0 ? h + ":" + two(m) + ":" + two(s) : two(m) + ":" + two(s)
                }
                readonly property bool saving: !framedoubler.recording && !!(framedoubler.recordingState && framedoubler.recordingState.finishing)
                Behavior on color { ColorAnimation { duration: Theme.d(Theme.durFast) } }
                Behavior on border.color { ColorAnimation { duration: Theme.d(Theme.durFast) } }

                Row {
                    id: recordRow
                    anchors.centerIn: parent
                    spacing: 7
                    Rectangle {
                        id: recordDot
                        width: 9; height: 9; radius: 4.5
                        anchors.verticalCenter: parent.verticalCenter
                        color: Theme.err
                        SequentialAnimation on opacity {
                            running: framedoubler.recording || recordControl.countdown > 0
                            loops: Animation.Infinite
                            NumberAnimation { to: 0.25; duration: framedoubler.recording ? 700 : 380; easing.type: Easing.InOutQuad }
                            NumberAnimation { to: 1.0; duration: framedoubler.recording ? 700 : 380; easing.type: Easing.InOutQuad }
                        }
                    }
                    Text {
                        id: recordLabel
                        width: head.compactActions ? Math.min(96, implicitWidth) : implicitWidth
                        elide: Text.ElideRight
                        anchors.verticalCenter: parent.verticalCenter
                        text: recordControl.countdown > 0 ? qsTr("录制 %1 秒").arg(recordControl.countdown)
                              : framedoubler.recording ? qsTr("停止 %1").arg(recordControl.elapsed)
                              : recordControl.saving ? qsTr("保存中…") : qsTr("录制")
                        color: Theme.t1
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsBody
                        font.weight: Font.Medium
                    }
                }
                ToolTip.visible: recordMouse.containsMouse && recordLabel.truncated
                ToolTip.text: recordLabel.text
                MouseArea {
                    id: recordMouse
                    objectName: "pro-record-mouse"
                    anchors.fill: parent
                    enabled: framedoubler.hasSource && !recordControl.saving
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: toggleRecording()
                    function toggleRecording() {
                        recordControl.forceActiveFocus(Qt.MouseFocusReason)
                        if (framedoubler.recording) { framedoubler.stopRecording("pro-button"); recordControl.countdown = 0; recordTick.stop(); return }
                        if (recordControl.countdown > 0) { recordControl.countdown = 0; recordTick.stop(); return }
                        if (framedoubler.preferences.recordAsk !== false) { framedoubler.navigate("record"); return }
                        recordControl.countdown = 3
                        recordTick.restart()
                    }
                }
                // The countdown number pops on every tick.
                NumberAnimation {
                    id: recordPop
                    target: recordLabel
                    property: "scale"
                    from: 1.18
                    to: 1.0
                    duration: Theme.d(Theme.durFast)
                    easing: Theme.spring
                }
                Timer {
                    id: recordTick
                    interval: 1000
                    repeat: true
                    onTriggered: {
                        if (!framedoubler.hasSource) { recordControl.countdown = 0; stop(); return }
                        recordControl.countdown -= 1
                        recordPop.restart()
                        if (recordControl.countdown <= 0) {
                            recordControl.countdown = 0
                            recordTick.stop()
                            framedoubler.startRecording("pro-button")
                        }
                    }
                }
            }
            VButton {
                id: presetBtn
                iconName: "layers"
                trailingIcon: "down"
                text: qsTr("预设：") + (framedoubler.currentPresetName || qsTr("사용자 설정"))
                tip: text
                maxTextWidth: head.compactActions ? 110 : 180
                onClicked: presetMenu.openAt(this, "down")
            }
            VButton {
                objectName: "pro-quick-setup"
                icon: true
                ghost: true
                iconName: "zap"
                tip: qsTr("快速设置")
                Accessible.name: tip
                onClicked: framedoubler.navigate("quick")
            }
            VButton {
                objectName: "pro-capture-tools"
                icon: true
                ghost: true
                iconName: "activity"
                tip: qsTr("캡처 진단")
                Accessible.name: tip
                onClicked: framedoubler.navigate("capturetools")
            }
            VButton {
                icon: true
                ghost: true
                iconName: framedoubler.recording ? "flag" : "folder"
                tip: framedoubler.recording ? qsTr("클립 마커 추가") : qsTr("보관함")
                enabled: !framedoubler.recording || framedoubler.recordingState.writing === true
                Accessible.name: tip
                onClicked: {
                    if (framedoubler.recording) framedoubler.addRecordingMarker()
                    else framedoubler.navigate("archive")
                }
            }
        }
    }

    // One geometry contract for this layout and Main's native video HWND.
    // These are available before the first layout pass when a source is opened.
    readonly property real videoColumnWidth: Math.max(1, root.width - root.inspectorWidth - 14 * 2 - 10)
    readonly property real metersHeight: Math.max(172, meter3Content.implicitHeight + 28, orbArea.neededHeight + latencyHeader.implicitHeight + 34)
    readonly property real pictureSpace: root.height - 14 * 2 - head.height - 10 - transport.height
    readonly property bool showMeters: root.onboardingActive || pictureSpace >= metersHeight + 10 + 80
    readonly property real videoCardHeight: {
        const available = pictureSpace - (showMeters ? metersHeight + 10 : 0)
        const aspect = framedoubler.previewAspect
        const fitted = Math.round(videoColumnWidth * 9 / 16)
        // Round the preview height without leaving a thin strip along the sides.
        const fit = showMeters && fitted <= available + 1 && (aspect < 0.2 || Math.abs(aspect - 16 / 9) < 0.001)
            ? fitted : available
        return transport.height + Math.max(1, fit)
    }
    readonly property rect videoViewport: Qt.rect(14, 14 + head.height + 10,
        root.videoColumnWidth, root.videoCardHeight - transport.height)

    // --- video + transport bar -------------------------------------------
    Rectangle {
        id: vwrap
        visible: !root.overlay
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.top: head.bottom
        anchors.topMargin: 10
        width: root.videoColumnWidth
        height: root.videoCardHeight
        radius: Theme.rCard
        color: Theme.card
        border.width: 1
        border.color: Theme.stroke
        clip: true

        // The native video window sits over the top of this; the bar is its foot.
        Item {
            id: videoArea
            objectName: "videoArea"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: parent.height - transport.height
            // Drawing an NR protection region: the native video window lets the
            // pointer through, so this catches the drag; the outline itself is
            // drawn by the bridge on a layered child of the video window.
            MouseArea {
                id: protectionDraw
                objectName: "pro-protection-draw"
                anchors.fill: parent
                enabled: false // Main.qml owns mask input on every page and in fullscreen.
                visible: enabled
                cursorShape: Qt.CrossCursor
                preventStealing: true
                property point start
                // Fractions of the video host, whatever the page layout is.
                function hostFraction(x, y) {
                    const content = protectionDraw.Window.contentItem
                    let host = null
                    for (let i = 0; content && i < content.children.length; ++i)
                        if (content.children[i].objectName === "videoHost") host = content.children[i]
                    const p = protectionDraw.mapToItem(content, x, y)
                    if (!host || host.width <= 0 || host.height <= 0) return Qt.point(x / width, y / height)
                    return Qt.point((p.x - host.x) / host.width, (p.y - host.y) / host.height)
                }
                onPressed: mouse => { start = hostFraction(mouse.x, mouse.y) }
                onPositionChanged: mouse => {
                    const p = hostFraction(mouse.x, mouse.y)
                    framedoubler.updateProtectionDraw(start.x, start.y, p.x, p.y)
                }
                onReleased: mouse => {
                    const p = hostFraction(mouse.x, mouse.y)
                    framedoubler.commitProtectionDraw(start.x, start.y, p.x, p.y)
                }
            }
            // 分屏对比: drag the divider (the presenter draws it) across the picture.
            MouseArea {
                objectName: "pro-compare-drag"
                anchors.fill: parent
                enabled: framedoubler.compareMode === 2 && framedoubler.protectionDrawShape.length === 0
                visible: enabled
                cursorShape: Qt.SplitHCursor
                preventStealing: true
                function drag(mouse) { framedoubler.setCompareSplitAt(protectionDraw.hostFraction(mouse.x, mouse.y).x) }
                onPressed: mouse => drag(mouse)
                onPositionChanged: mouse => { if (pressed) drag(mouse) }
            }
            Shortcut {
                sequence: "Escape"
                enabled: root.visible && !root.onboardingActive && (!root.shell || !root.shell.fullscreen) &&
                         framedoubler.protectionDrawShape.length > 0
                onActivated: framedoubler.beginProtectionDraw("")
            }
            // FrameDoubler empty state (assets/ui/02-capture-connect): the two inputs, one click away.
            Column {
                id: emptyState
                anchors.centerIn: parent
                visible: !framedoubler.hasSource
                spacing: 16
                readonly property bool lost: framedoubler.captureState === "failed"
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: emptyState.lost ? framedoubler.captureStateText : framedoubler.statusText
                    color: emptyState.lost ? Theme.err : Theme.t3
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsH3
                }
                Text {
                    objectName: "pro-empty-hint"
                    visible: emptyState.lost
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(420, emptyState.parent ? emptyState.parent.width - 48 : 420)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    text: framedoubler.captureStateHint
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsBody
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: 10
                    visible: !framedoubler.openingSource
                    VButton {
                        objectName: "pro-empty-reconnect"
                        visible: emptyState.lost && framedoubler.hasCaptureSession
                        primary: true
                        iconName: "refresh"
                        text: qsTr("다시 연결")
                        onClicked: framedoubler.resumeCaptureSession()
                    }
                    VButton {
                        objectName: "pro-empty-capture"
                        primary: !(emptyState.lost && framedoubler.hasCaptureSession)
                        iconName: "video"
                        text: qsTr("캡처 카드 연결")
                        onClicked: framedoubler.openCaptureDialog()
                    }
                }
            }
            // Over a running session: no signal or recovering.
            FdCaptureStatePill { objectName: "pro-capture-state"; runningOnly: true; anchors.centerIn: parent }
        }

        // Capture status and preview controls.
        Item {
            id: transport
            objectName: "pro-transport"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            readonly property bool compact: fileTransport && width < 520
            readonly property bool fileTransport: framedoubler.hasSource && !framedoubler.isCapture
            readonly property bool captureActive: !fileTransport && (framedoubler.captureState === "live" || framedoubler.captureState === "black")
            readonly property real captureRoom: Math.max(0, width - playbackActions.width - 10)
            readonly property bool timeShown: !fileTransport && framedoubler.hasSource && framedoubler.isCapture
            // Reserved for h:mm:ss so the row count, and with it the picture, stays put as the clock grows.
            readonly property real timeRoom: timeShown ? 8 + Math.ceil(Math.max(captureTime.implicitWidth, captureTimeReserve.advanceWidth)) : 0
            readonly property real trendStart: Math.min(Math.round((width - latencyTrend.width) / 2), captureRoom - latencyTrend.width)
            readonly property bool twoCaptureRows: captureActive && trendStart < captureStatus.implicitWidth + timeRoom + 12
            height: compact || twoCaptureRows ? 68 : 34
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            VTag {
                id: captureStatus
                objectName: "pro-capture-status"
                visible: !transport.fileTransport
                width: Math.min(implicitWidth, Math.max(0, transport.captureRoom - transport.timeRoom))
                y: Math.round((34 - height) / 2)
                live: framedoubler.captureState === "live"
                text: framedoubler.captureStateText
                kind: framedoubler.captureStateLevel === "ok" ? "ok"
                    : framedoubler.captureStateLevel === "warn" || framedoubler.captureStateLevel === "err" ? "warn" : ""
                elideText: true
                readonly property string formatText: transport.captureActive && framedoubler.sourceFormatText.length > 0
                    ? qsTr("입력 형식: %1").arg(framedoubler.sourceFormatText) : ""
                readonly property string details: [framedoubler.captureStateHint, formatText, framedoubler.captureColorHint].filter(s => s && s.length > 0).join("\n")
                Accessible.name: text
                Accessible.description: details
                HoverHandler { id: captureStatusHover }
                ToolTip.visible: captureStatusHover.hovered && details.length > 0
                ToolTip.text: details
            }
            Text {
                id: captureTime
                objectName: "pro-capture-time"
                visible: transport.timeShown
                x: captureStatus.x + captureStatus.width + 8
                y: Math.round((34 - height) / 2)
                text: framedoubler.positionText
                color: Theme.t2
                font.family: Theme.fontUi
                font.pixelSize: Theme.fsSmall
                Accessible.role: Accessible.StaticText
                Accessible.name: framedoubler.captureStateText + " · " + text
            }
            TextMetrics { id: captureTimeReserve; font: captureTime.font; text: "0:00:00" }
            FdLatencyTrend {
                id: latencyTrend
                sampling: transport.captureActive
                visible: sampling
                width: Math.min(implicitWidth, transport.width)
                x: Math.max(0, transport.twoCaptureRows ? Math.round((transport.width - width) / 2) : transport.trendStart)
                y: (transport.twoCaptureRows ? 34 : 0) + Math.round((34 - height) / 2)
            }
            RowLayout {
                visible: transport.fileTransport
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.rightMargin: transport.compact ? 0 : playbackActions.width + 10
                height: 34
                spacing: 10
                Item {
                    objectName: "pro-play"
                    visible: transport.fileTransport
                    implicitWidth: 28; implicitHeight: 28
                    VIcon {
                        anchors.centerIn: parent
                        name: (framedoubler.running && !framedoubler.paused) ? "pause" : "play"
                        color: Theme.t2
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: framedoubler.togglePlayPause() }
                }
                Text {
                    visible: transport.fileTransport
                    text: framedoubler.positionText
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSmall
                }
                Item {
                    id: proSeekArea
                    objectName: "pro-seek"
                    visible: transport.fileTransport
                    Layout.fillWidth: true
                    implicitHeight: 14
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width
                        height: 3
                        radius: 9
                        color: Qt.rgba(1, 1, 1, 0.14)
                        // White; the sunset gradient along the rail in the dusk palette.
                        Rectangle {
                            width: parent.width * proSeekArea.frac
                            height: parent.height
                            radius: 9
                            color: "#FFFFFF"
                            visible: !Theme.accentGradient
                        }
                        VAccentFill {
                            width: parent.width * proSeekArea.frac
                            height: parent.height
                            radius: 9
                            farEnd: true
                            span: parent.width
                            visible: Theme.accentGradient
                        }
                    }
                    // Press or drag anywhere on the rail: the picture follows the
                    // pointer (a seek every 120 ms) and lands on release.
                    property bool scrubbing: false
                    property real scrubFrac: 0
                    readonly property real frac: scrubbing ? scrubFrac : Math.max(0, Math.min(1, framedoubler.progress))
                    Rectangle {
                        width: 11; height: 11; radius: 5.5
                        color: "#FFFFFF"
                        anchors.verticalCenter: parent.verticalCenter
                        x: proSeekArea.frac * proSeekArea.width - width / 2
                        visible: proSeekMouse.containsMouse || proSeekArea.scrubbing
                    }
                    Timer {
                        id: proScrubSeek
                        // Restarted on every move, so it fires only once the drag settles
                        // (see CineBar.qml for why overlapping seeks break playback).
                        interval: 250
                        onTriggered: if (proSeekArea.scrubbing) framedoubler.seekTo(framedoubler.timelineSeconds(proSeekArea.scrubFrac))
                    }
                    MouseArea {
                        id: proSeekMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: framedoubler.timelineSeekable
                        cursorShape: Qt.PointingHandCursor
                        preventStealing: true
                        function fracAt(x) { return Math.max(0, Math.min(1, x / Math.max(1, proSeekArea.width))) }
                        onPressed: mouse => { proSeekArea.scrubFrac = fracAt(mouse.x); proSeekArea.scrubbing = true }
                        onPositionChanged: mouse => {
                            if (!proSeekArea.scrubbing) return
                            proSeekArea.scrubFrac = fracAt(mouse.x)
                            proScrubSeek.restart()
                        }
                        onReleased: mouse => {
                            proScrubSeek.stop()
                            const target = framedoubler.timelineSeconds(fracAt(mouse.x))
                            proSeekArea.scrubbing = false
                            framedoubler.seekTo(target)
                        }
                        onCanceled: { proScrubSeek.stop(); proSeekArea.scrubbing = false }
                    }
                }
                Text {
                    text: framedoubler.durationText
                    visible: transport.fileTransport && !framedoubler.liveTimeshift.available
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSmall
                }
                VButton {
                    objectName: "pro-return-live"
                    visible: framedoubler.liveTimeshift.available
                    ghost: true
                    text: qsTr("回到直播")
                    onClicked: framedoubler.returnToLive()
                }
            }
            RowLayout {
                id: playbackActions
                objectName: "pro-transport-actions"
                anchors.right: parent.right
                y: transport.compact ? 34 : 0
                height: 34
                spacing: 10
                PlaybackRateButton { objectName: "pro-playback-rate" }
                RotateButton { objectName: "pro-rotate"; visible: transport.fileTransport }
                VTag {
                    objectName: "pro-fg-tag"
                    visible: framedoubler.hasSource
                    kind: framedoubler.fgEnabled ? "acc" : ""
                    text: framedoubler.fgEnabled ? framedoubler.fgMultiplier + "X" : qsTr("补帧关")
                }
                component BarButton: Item {
                    id: barBtn
                    property string glyph: ""
                    property color glyphColor: barHover.hovered ? Theme.t1 : Theme.t2
                    property string tip: ""
                    signal tapped()
                    implicitWidth: 28; implicitHeight: 28
                    VIcon {
                        anchors.centerIn: parent
                        name: barBtn.glyph
                        color: barBtn.glyphColor
                    }
                    HoverHandler { id: barHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: barBtn.tapped() }
                    ToolTip.visible: barHover.hovered
                    ToolTip.text: barBtn.tip
                }
                BarButton {
                    id: captionButton
                    objectName: "pro-game-subtitles"
                    readonly property bool captionsOn: framedoubler.gameSub.enabled
                    visible: framedoubler.isCapture && framedoubler.gameSub.available
                    glyph: "cc"
                    glyphColor: captionsOn ? Theme.bgOuter : Theme.t2
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("GTA 6 게임 자막")
                    Accessible.checked: captionsOn
                    Accessible.onPressAction: tapped()
                    Rectangle {
                        anchors.centerIn: parent
                        width: 24; height: 22; radius: 5
                        z: -1
                        visible: captionButton.captionsOn
                        color: Theme.ok
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 20; height: 2; radius: 1
                        rotation: 45
                        antialiasing: true
                        visible: !captionButton.captionsOn
                        color: captionButton.glyphColor
                    }
                    tip: (captionsOn ? qsTr("게임 자막 끄기") : qsTr("게임 자막 켜기")) + " (Shift+F7)"
                    onTapped: framedoubler.gameSub.enabled = !framedoubler.gameSub.enabled
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: FdHelpCatalog.requested("gamesub")
                    }
                }
                BarButton {
                    id: proAudioButton
                    objectName: "pro-audio-tracks"
                    glyph: proAudioMenu.captureSource ? (proAudioMenu.monitorOff ? "vol-off" : "vol") : "music"
                    tip: proAudioMenu.buttonLabel
                    visible: framedoubler.hasSource && (!framedoubler.isCapture || proAudioMenu.captureSource)
                    onTapped: {
                        if (proAudioMenu.captureSource)
                            framedoubler.setPreference("captureAudioMonitor", proAudioMenu.monitorOff)
                        else
                            proAudioMenu.openAt(proAudioButton, "up")
                    }
                    TapHandler {
                        enabled: proAudioMenu.captureSource
                        acceptedButtons: Qt.RightButton
                        onTapped: proAudioMenu.openAt(proAudioButton, "up")
                    }
                }
                // Fullscreen, at the picture's bottom-right corner where players put it.
                Item {
                    objectName: "pro-fullscreen"
                    implicitWidth: 28; implicitHeight: 28
                    VIcon { anchors.centerIn: parent; name: "max"; color: fullHover.hovered ? Theme.t1 : Theme.t2 }
                    HoverHandler { id: fullHover; cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: root.requestFullscreen() }
                    ToolTip.visible: fullHover.hovered
                    ToolTip.text: qsTr("全屏（双击画面 / F12）· 全屏后按 %1 打开快速调节").arg("Home")
                }
            }
        }
    }

    // --- meters (at least 172px, three cards) -----------------------------
    RowLayout {
        id: meters
        visible: !root.overlay && root.showMeters
        anchors.left: vwrap.left
        anchors.top: vwrap.bottom
        anchors.topMargin: 10
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        width: vwrap.width
        spacing: 10

        // Card 1: signal chain. Reported values only.
        // A narrow picture column (wide inspector, small window) drops this card
        // first, so the stage timings beside it keep room to read.
        Rectangle {
            id: meter1
            visible: meters.width >= 700
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 192
            // Use pixel widths in the same range as the minimum. A ratio
            // below the minimum is clamped and would squeeze the other cards.
            Layout.preferredWidth: 210
            Layout.horizontalStretchFactor: 2
            radius: Theme.rCard
            color: Theme.card
            border.width: 1
            border.color: Theme.stroke
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    VEyebrow { Layout.fillWidth: true; text: qsTr("信号") }
                    // 刷新显示器状态: Windows HDR, refresh rate and variable refresh are
                    // read on events only (startup, a display or monitor change, the
                    // 可变刷新 switch turned on); this asks the driver again.
                    Item {
                        implicitWidth: 22; implicitHeight: 22
                        VButton {
                            objectName: "pro-display-refresh"
                            anchors.fill: parent
                            visible: !framedoubler.displayChecking
                            icon: true; ghost: true; iconName: "refresh"; tip: qsTr("刷新显示器状态")
                            onClicked: framedoubler.recheckDisplay()
                        }
                        VSpinner { anchors.centerIn: parent; visible: framedoubler.displayChecking }
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 14
                    rowSpacing: 4
                    Text { text: qsTr("输入"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        text: framedoubler.sourceSummary.length > 0
                              ? framedoubler.sourceSummary + " · " + framedoubler.sourceFps.toFixed(2)
                              : "—"
                        color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                    }
                    Text { text: qsTr("输出"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        text: framedoubler.outputSummary.length > 0 ? framedoubler.outputSummary : "—"
                        color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                    }
                    Text { text: qsTr("光流"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        text: framedoubler.flowBackend.length > 0 ? framedoubler.flowBackend : qsTr("未执行")
                        color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                    }
                    Text { text: qsTr("色彩"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        Layout.fillWidth: true
                        readonly property string statusText: framedoubler.colorStatus
                        readonly property bool hasWarning: statusText.includes("\n")
                        text: statusText.length > 0 ? statusText.replace(/\n/g, " · ") : "—"
                        color: framedoubler.captureColorHint || hasWarning ? Theme.warn : Theme.t1
                        font.family: Theme.fontUi; font.pixelSize: 12
                        HoverHandler { id: colorHover }
                        ToolTip.visible: colorHover.hovered && (truncated || hasWarning || !!framedoubler.captureColorHint)
                        ToolTip.text: [statusText, framedoubler.captureColorHint].filter(Boolean).join("\n")
                        horizontalAlignment: Text.AlignRight
                        fontSizeMode: Text.HorizontalFit
                        minimumPixelSize: 10
                        elide: Text.ElideRight
                    }
                    // The shown monitor: the video's while playing, otherwise the window's.
                    Text { text: qsTr("系统 HDR"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        objectName: "pro-display-hdr"
                        Layout.fillWidth: true
                        text: framedoubler.displayHdr > 0 ? qsTr("开") : framedoubler.displayHdr === 0 ? qsTr("关") : qsTr("未知")
                        color: Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                    }
                    Text { text: qsTr("可变刷新"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        objectName: "pro-display-vrr"
                        Layout.fillWidth: true
                        text: framedoubler.vrrSummary + (framedoubler.displayRefreshHz > 0 ? " · " + framedoubler.displayRefreshHz.toFixed(0) + " Hz" : "")
                        color: framedoubler.vrrState >= 4 ? Theme.ok : Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                    }
                    // Network / server playback (#48): buffer, download speed, reconnects.
                    Text { visible: framedoubler.networkActive; text: qsTr("网络"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12 }
                    Text {
                        objectName: "pro-network-summary"
                        visible: framedoubler.networkActive
                        Layout.fillWidth: true
                        text: framedoubler.networkSummary
                        color: framedoubler.networkHolding ? Theme.warn : Theme.t1; font.family: Theme.fontUi; font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                        // The card is narrow: the three figures wrap instead of losing the last one.
                        wrapMode: Text.WordWrap
                        maximumLineCount: 3
                        elide: Text.ElideRight
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }

        // Card 2: what the PC latency of the last second is made of. Only measured parts are
        // shown, one ring each: the GPU stages that ran, the FG pacing hold and the rest.
        // A ring is that part's share of the total.
        Rectangle {
            id: meter2
            objectName: "pro-meter-stages"
            readonly property var breakdown: framedoubler.latencyBreakdown || ({})
            readonly property var rows: breakdown.rows || []
            readonly property bool known: breakdown.known === true
            clip: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Narrower than the frame rate card beside it.
            Layout.minimumWidth: 220
            Layout.preferredWidth: 230
            Layout.horizontalStretchFactor: 2
            radius: Theme.rCard
            color: Theme.card
            border.width: 1
            border.color: Theme.stroke
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 6
                // The full title when it fits beside the total, else the short one; the
                // total drops below the title when even that does not fit.
                GridLayout {
                    id: latencyHeader
                    Layout.fillWidth: true
                    readonly property string fullTitle: qsTr("PC 내부 지연 구성 · 최근 1초 평균")
                    readonly property string shortTitle: qsTr("PC 내부 지연 구성")
                    TextMetrics { id: fullTitleMetrics; font: latencyTitle.font; text: latencyHeader.fullTitle }
                    TextMetrics { id: shortTitleMetrics; font: latencyTitle.font; text: latencyHeader.shortTitle }
                    // The help mark sits right after the title.
                    // Use the card width so the title never resizes its own row during layout.
                    readonly property real titleSpace: Math.max(0, meter2.width - 28 - 20)
                    readonly property real room: titleSpace - latencyTotal.implicitWidth - columnSpacing
                    columns: shortTitleMetrics.advanceWidth <= room ? 2 : 1
                    columnSpacing: 8
                    rowSpacing: 2
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        VEyebrow {
                            id: latencyTitle
                            text: fullTitleMetrics.advanceWidth <= latencyHeader.room ? latencyHeader.fullTitle : latencyHeader.shortTitle
                            Layout.maximumWidth: latencyHeader.columns === 2 ? latencyHeader.room : latencyHeader.titleSpace
                            elide: Text.ElideRight
                        }
                        VHelp { topicId: "latency-parts"; Layout.alignment: Qt.AlignVCenter }
                        Item { Layout.fillWidth: true }
                    }
                    Text {
                        id: latencyTotal
                        objectName: "pro-latency-total"
                        text: meter2.known ? qsTr("합계 %1 ms").arg(Number(meter2.breakdown.totalMs).toFixed(1)) : qsTr("합계 —")
                        color: meter2.known ? Theme.t1 : Theme.t3
                        font.family: Theme.fontUi
                        font.pixelSize: 11
                        HoverHandler { id: totalHover }
                        ToolTip.visible: totalHover.hovered && meter2.known
                        ToolTip.text: qsTr("실제 프레임이 FrameDoubler에 도착한 뒤 화면 제출을 마칠 때까지의 시간입니다. 프리뷰 아래 지연 그래프와 같은 값입니다.") + "\n"
                            + qsTr("平均 ") + Number(meter2.breakdown.totalMs || 0).toFixed(2) + " ms · P95 "
                            + Number(meter2.breakdown.p95Ms || 0).toFixed(2) + qsTr(" ms（最近一秒）")
                    }
                }
                // Columns and ring size are chosen for the largest rings that fit; a label
                // wraps onto a second line before the rings shrink.
                Item {
                    id: orbArea
                    objectName: "pro-stage-grid"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: meter2.rows.length > 0
                    readonly property int count: meter2.rows.length
                    readonly property real gapX: 8
                    readonly property real gapY: 8
                    readonly property real lineHeight: 13
                    FontMetrics { id: orbLabelMetrics; font.family: Theme.fontUi; font.pixelSize: 10 }
                    readonly property real widestLabel: {
                        let w = 0
                        for (const r of meter2.rows) w = Math.max(w, Math.ceil(orbLabelMetrics.advanceWidth(r.label || "")) + 4)
                        return w
                    }
                    // Room for 44px rings, so the preview leaves the meters enough height.
                    readonly property real neededHeight: {
                        if (!count) return 0
                        const c = Math.max(1, Math.min(count, Math.floor((width + gapX) / (44 + gapX))))
                        const lines = widestLabel <= (width - (c - 1) * gapX) / c ? 1 : 2
                        const r = Math.ceil(count / c)
                        return r * (44 + lines * lineHeight + 4) + (r - 1) * gapY
                    }
                    readonly property var plan: {
                        let best = { cols: 1, size: 0, cell: width, lines: 1 }
                        for (let c = 1; c <= Math.max(1, count); ++c) {
                            const r = Math.ceil(count / c)
                            const cell = (width - (c - 1) * gapX) / c
                            const lines = widestLabel <= cell ? 1 : 2
                            const byHeight = (height - (r - 1) * gapY) / r - lines * lineHeight - 4
                            const size = Math.min(cell, byHeight, 64)
                            if (size > best.size + 0.5) best = { cols: c, size: size, cell: cell, lines: lines }
                        }
                        return best
                    }
                    GridLayout {
                        anchors.centerIn: parent
                        columns: orbArea.plan.cols
                        columnSpacing: orbArea.gapX
                        rowSpacing: orbArea.gapY
                        // The model is the row count, not the list: the list is a new array on
                        // every snapshot, and a list model rebuilt the rings each time.
                        Repeater {
                            model: orbArea.count
                            delegate: ProPerfOrb {
                                required property int index
                                readonly property var part: meter2.rows[index] || ({ label: "", ms: 0, p95: 0, fraction: 0, color: "transparent" })
                                objectName: "latency-orb"
                                Layout.alignment: Qt.AlignHCenter | Qt.AlignTop
                                size: Math.max(30, Math.floor(orbArea.plan.size))
                                labelWidth: Math.floor(orbArea.plan.cell)
                                labelLines: orbArea.plan.lines
                                known: true
                                accent: part.color
                                fraction: part.fraction
                                value: Number(part.ms || 0).toFixed(1) + "ms"
                                label: part.label
                                tip: part.label + "\n" + (part.note ? part.note + "\n" : "") + qsTr("平均 ") + Number(part.ms || 0).toFixed(2) + " ms"
                                    + (part.p95 > 0 ? " · P95 " + Number(part.p95).toFixed(2) : "") + qsTr(" ms（最近一秒）")
                            }
                        }
                    }
                }
                Text {
                    objectName: "pro-latency-empty"
                    visible: meter2.rows.length === 0
                    Layout.fillWidth: true
                    Layout.topMargin: 10
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: framedoubler.hasSource ? qsTr("측정 중") : qsTr("캡처를 시작하면 표시합니다.")
                    color: Theme.t3
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSmall
                }
                Item { Layout.fillHeight: true; visible: meter2.rows.length === 0 }
            }
        }

        // Card 3: frame rate and cadence.
        Rectangle {
            id: meter3
            readonly property bool wide: width >= 380
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 240
            Layout.preferredWidth: 300
            Layout.horizontalStretchFactor: 3
            radius: Theme.rCard
            color: Theme.card
            border.width: 1
            border.color: Theme.stroke
            // FrameDoubler: one centred column - output fps, 1% low, the in-between strip while FG runs,
            // bar meters instead of ring gauges, and the run status (user request 2026-11-27).
            ColumnLayout {
                id: meter3Content
                anchors.fill: parent
                anchors.margins: 14
                spacing: 8
                // The submit rate is the headline, as an overlay such as RTSS shows it: both count Present
                // calls. The 1% low is the 99th-percentile present interval of the last 10 s.
                // FrameDoubler (user request 2026-11-27): no "프레임률과 표시 간격" heading, and the 1% low
                // sits to the right of the headline instead of under it.
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 6
                    Text {
                        objectName: "fps-submit"
                        text: framedoubler.submitFpsKnown ? framedoubler.submitFps.toFixed(1) : "—"
                        color: framedoubler.submitFpsKnown ? Theme.ok : Theme.t3
                        font.family: Theme.fontUi
                        font.pixelSize: 30
                        font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
                    }
                    Text {
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 5
                        text: framedoubler.submitFpsLabel + " fps"
                        color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 12
                    }
                    Rectangle {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.leftMargin: 6
                        Layout.rightMargin: 6
                        implicitWidth: 1
                        implicitHeight: 26
                        color: Theme.stroke2
                    }
                    ColumnLayout {
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 3
                        spacing: 0
                        Text { text: qsTr("1% low"); color: Theme.t3; font.family: Theme.fontUi; font.pixelSize: 11 }
                        Text {
                            objectName: "fps-low1"
                            text: framedoubler.submitLowFpsKnown ? framedoubler.submitLowFps.toFixed(1) : "—"
                            color: Theme.t1
                            font.family: Theme.fontUi
                            font.pixelSize: 15
                            font.weight: Font.DemiBold; font.variableAxes: Theme.axesDemiBold
                        }
                    }
                }
                FdFrameStrip { Layout.alignment: Qt.AlignHCenter; cells: meter3.wide ? 20 : 14 }
                FdPerfMeters {
                    Layout.fillWidth: true
                    Layout.leftMargin: meter3.wide ? 16 : 0
                    Layout.rightMargin: meter3.wide ? 16 : 0
                    compact: meter3.height < 250
                }
                Item { Layout.fillHeight: true }
                // Run status, centred: a tone dot and the summary the status light shows.
                ColumnLayout {
                    id: meter3Status
                    Layout.fillWidth: true
                    spacing: 3
                    readonly property string action: framedoubler.runStatusAction
                    readonly property color tone: framedoubler.runStatusLevel === "ok" ? Theme.ok
                                                : framedoubler.runStatusLevel === "warn" ? Theme.warn
                                                : framedoubler.runStatusLevel === "err" ? Theme.err : Theme.t3
                    Text {
                        objectName: "run-active-options"
                        Layout.fillWidth: true
                        visible: framedoubler.runOptions.length > 0
                        text: qsTr("已开启：%1").arg(framedoubler.runOptions.join("；"))
                        color: Theme.t3
                        font.family: Theme.fontUi
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    // A nested layout fills the width by default and pinned the text left; centre the text itself.
                    Text {
                        objectName: "run-status"
                        Layout.fillWidth: true
                        text: "● " + framedoubler.runStatus + (meter3Status.action.length > 0 ? " · " + meter3Status.action : "")
                        color: meter3Status.tone
                        font.family: Theme.fontUi
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }

    // --- inspector (440px by default, rows 2-3) ----------------------------
    // The panel can be widened by dragging the gap between it and the picture
    // (field request 2026-10-05); the width is remembered, a double click on the
    // gap returns to 440px (six tabs with favourites). It never goes narrower than
    // that, and the picture keeps at least 640px, where the meters under it still read.
    readonly property real inspectorBase: 440
    readonly property real inspectorMax: Math.max(inspectorBase, root.width - 14 * 2 - 10 - 640)
    property real inspectorDrag: -1
    readonly property real inspectorWidth: Math.max(inspectorBase, Math.min(inspectorMax,
        inspectorDrag >= 0 ? inspectorDrag : Number(framedoubler.preferences.listInspectorWidth || inspectorBase)))
    MouseArea {
        id: inspectorSplit
        objectName: "pro-inspector-split"
        visible: !root.overlay
        x: insp.x - 10
        y: insp.y
        width: 10
        height: insp.height
        cursorShape: Qt.SplitHCursor
        hoverEnabled: true
        preventStealing: true
        property real pressX: 0
        property real pressWidth: 0
        onPressed: mouse => {
            pressX = mapToItem(root, mouse.x, 0).x
            pressWidth = root.inspectorWidth
            root.inspectorDrag = pressWidth
        }
        onPositionChanged: mouse => {
            if (!pressed) return
            root.inspectorDrag = Math.max(root.inspectorBase, Math.min(root.inspectorMax, pressWidth - (mapToItem(root, mouse.x, 0).x - pressX)))
        }
        onReleased: {
            const width = Math.round(root.inspectorWidth)
            root.inspectorDrag = -1
            framedoubler.setPreference("listInspectorWidth", width)
        }
        onCanceled: root.inspectorDrag = -1
        onDoubleClicked: framedoubler.setPreference("listInspectorWidth", root.inspectorBase)
        // A hairline handle while the pointer is on the gap.
        Rectangle {
            anchors.centerIn: parent
            width: 3
            height: 36
            radius: 1.5
            color: inspectorSplit.pressed ? Theme.accent : Qt.rgba(1, 1, 1, 0.28)
            opacity: inspectorSplit.containsMouse || inspectorSplit.pressed ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.d(150) } }
        }
        // Beside the pointer: the attached tip sat at the top of this full-height strip.
        ToolTip {
            visible: inspectorSplit.containsMouse && !inspectorSplit.pressed
            delay: 600
            x: -implicitWidth - 6
            y: inspectorSplit.mouseY + 16
            text: qsTr("拖动调整参数面板宽度 · 双击还原")
        }
    }
    Rectangle {
        id: insp
        objectName: "pro-inspector"
        readonly property bool videoCover: root.overlay
        property real coverRadius: radius
        anchors.right: parent.right
        anchors.rightMargin: 14
        anchors.top: head.bottom
        anchors.topMargin: 10
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        width: root.overlay ? root.inspectorBase : root.inspectorWidth
        radius: Theme.rCard
        color: Theme.card
        border.width: 1
        border.color: Theme.stroke
        clip: true
        // Quick-adjust: the same panel on the left edge of the fullscreen picture.
        states: State {
            name: "overlay"
            when: root.overlay
            AnchorChanges { target: insp; anchors.right: undefined; anchors.left: root.left; anchors.top: root.top }
            PropertyChanges { target: insp; anchors.leftMargin: 16; anchors.topMargin: 16; anchors.bottomMargin: 16 }
        }
        // A click on the panel's own background is not a click on the picture.
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: wheel => wheel.accepted = true }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: root.tab === "color" ? insp.border.width : 0
            anchors.rightMargin: root.tab === "color" ? insp.border.width : 0
            spacing: 0

            // .insp-tabs: the favourites star first, then five tabs of equal width, 30px, radius 9.
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 8
                spacing: 2
                Repeater {
                    model: [
                        { id: "fav", label: qsTr("收藏"), star: true },
                        { id: "quality", label: qsTr("画质") },
                        { id: "fg", label: qsTr("补帧") },
                        { id: "color", label: qsTr("色彩") },
                        { id: "audio", label: qsTr("声音") },
                        { id: "display", label: qsTr("显示") }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool starTab: modelData.star === true
                        objectName: "pro-tab-" + modelData.id
                        Layout.fillWidth: !starTab
                        implicitWidth: starTab ? 40 : tabLabel.implicitWidth + 10
                        implicitHeight: Math.max(30, tabLabel.implicitHeight + 8)
                        radius: 9
                        activeFocusOnTab: true
                        Accessible.role: Accessible.PageTab
                        Accessible.name: modelData.label
                        Accessible.selected: root.tab === modelData.id
                        Accessible.onPressAction: root.tab = modelData.id
                        Keys.onSpacePressed: root.tab = modelData.id
                        Keys.onReturnPressed: root.tab = modelData.id
                        Keys.onEnterPressed: root.tab = modelData.id
                        border.width: activeFocus ? 2 : 0
                        border.color: Theme.accent
                        color: root.tab === modelData.id ? Theme.card3
                             : tabHover.hovered ? Qt.rgba(1, 1, 1, 0.04) : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.d(200) } }
                        VIcon {
                            anchors.centerIn: parent
                            visible: parent.starTab
                            name: "starfilled"
                            size: 16
                            color: FdFavorites.starColor
                            opacity: root.tab === "fav" || tabHover.hovered ? 1 : 0.75
                        }
                        ToolTip.visible: starTab && tabHover.hovered
                        ToolTip.delay: 500
                        ToolTip.text: modelData.label
                        Text {
                            id: tabLabel
                            visible: !parent.starTab
                            width: Math.max(1, parent.width - 6)
                            anchors.centerIn: parent
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: modelData.label
                            color: root.tab === modelData.id ? Theme.t1 : Theme.t2
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsBody
                            font.weight: Font.Medium
                        }
                        HoverHandler { id: tabHover; cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: root.tab = modelData.id }
                    }
                }
            }

            // Show the active path. The menu keeps every stage, including disabled layers.
            Basic.AbstractButton {
                id: orderBar
                objectName: "pro-processing-order"
                Layout.fillWidth: true
                Layout.leftMargin: 10
                Layout.rightMargin: 10
                Layout.preferredHeight: 34
                Layout.minimumWidth: 0
                visible: root.tab === "fav" && insp.height >= 240
                hoverEnabled: true
                horizontalPadding: 10
                readonly property var stages: [{
                    type: "dedup", index: -1, label: qsTr("去除重复帧"),
                    enabled: Number(framedoubler.contentRate || 0) !== 0
                }].concat(Array.from(framedoubler.chain || []))
                readonly property var activeStages: stages.filter(stage => stage.enabled)
                function shortLabel(stage) {
                    switch (stage.type) {
                    case "frame-generation":
                        return (framedoubler.fgBackendName === "vfg" ? "VFG" : "DLSS") + " " + framedoubler.fgMultiplier + "×"
                    case "nr": return "NR"
                    case "sr": return "SR"
                    case "video-hdr": return "HDR"
                    case "aa": return "AA"
                    default: return stage.label
                    }
                }
                readonly property string pathText: {
                    const labels = activeStages.map(stage => shortLabel(stage))
                    if (!labels.length) labels.push(qsTr("输出"))
                    return [qsTr("输入")].concat(labels).join("  →  ")
                }
                Accessible.name: qsTr("处理顺序")
                Accessible.description: pathText
                ToolTip.visible: hovered && !orderMenu.visible
                ToolTip.delay: 500
                ToolTip.text: (orderPath.truncated ? pathText + "\n" : "") + qsTr("点击定位")
                // A press outside closes the menu before the bar sees it; that click only closes.
                property bool menuWasOpen: false
                function clearMenuWasOpen() { menuWasOpen = false }
                onPressed: menuWasOpen = orderMenu.opened || orderMenu.justClosed
                onReleased: Qt.callLater(clearMenuWasOpen)
                onClicked: {
                    if (menuWasOpen) {
                        orderMenu.close()
                        return
                    }
                    orderMenu.items = stages.map((stage, i) => ({
                        label: String(i + 1).padStart(2, "0") + "    " + stage.label,
                        tag: stage.enabled ? qsTr("开") : qsTr("关"),
                        tagKind: stage.enabled ? "ok" : "",
                        stage: stage
                    }))
                    orderMenu.openAt(orderBar, "down")
                }
                background: Rectangle {
                    radius: Theme.rCtl
                    color: orderBar.hovered || orderMenu.visible ? Theme.card3 : Theme.card2
                    border.color: orderBar.visualFocus ? Theme.accent : Theme.stroke
                }
                contentItem: RowLayout {
                    spacing: 9
                    Text {
                        Layout.maximumWidth: orderBar.width * 0.3
                        text: qsTr("处理顺序")
                        elide: Text.ElideRight
                        font.family: Theme.fontUi
                        font.pixelSize: Theme.fsSmall
                        font.weight: Font.Medium
                        color: Theme.t2
                    }
                    Rectangle { implicitWidth: 1; implicitHeight: 13; color: Theme.stroke2 }
                    Text {
                        id: orderPath
                        objectName: "pro-processing-summary"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: orderBar.pathText
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                        font.family: Theme.fontUi
                        font.pixelSize: 12
                        color: orderBar.activeStages.length ? Theme.t1 : Theme.t3
                    }
                    VIcon { name: "down"; size: 13; color: Theme.t2; rotation: orderMenu.visible ? 180 : 0 }
                }
                HoverHandler { cursorShape: Qt.PointingHandCursor }
            }

            // Body. Each tab shows the controls the engine actually has; where the
            // engine has no control yet, the panel says so instead of offering one
            // that would do nothing.
            Flickable {
                id: inspFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: 8
                contentHeight: body.implicitHeight
                clip: true
                ScrollBar.vertical: VScrollBar {
                    id: inspectorScroll
                    objectName: "pro-inspector-scrollbar"
                    wide: root.tab === "color" || root.tab === "quality" || root.tab === "fav"
                }

                ColumnLayout {
                    id: body
                    // Cards and rows inside take part in the favourites tab (FdFavorites.attach).
                    readonly property bool favoriteScope: true
                    // CSS thin scrollbars consume 10px on the reference host;
                    // reserve their gutter instead of drawing over the colour card.
                    width: parent.width - 20 - ((root.tab === "quality" || root.tab === "fav" || (root.tab === "color" && inspectorScroll.size < 1)) ? inspectorScroll.implicitWidth : 0)
                    x: 10
                    spacing: 6

                    // --- 收藏 -------------------------------------------------
                    ColumnLayout {
                        objectName: "pro-favorites-empty"
                        Layout.fillWidth: true
                        Layout.topMargin: 28
                        Layout.leftMargin: 12
                        Layout.rightMargin: 12
                        visible: root.tab === "fav" && FdFavorites.keys.length === 0
                        spacing: 8
                        VIcon { Layout.alignment: Qt.AlignHCenter; name: "star"; size: 30; color: FdFavorites.starColor }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: qsTr("还没有收藏的设置")
                            color: Theme.t1
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsBody
                            font.weight: Font.Medium
                        }
                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            text: qsTr("点击各项名称旁的空星，常用设置就会集中到这里。")
                            color: Theme.t3
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsSmall
                        }
                    }
                    // --- 补帧 -------------------------------------------------
                    // pages-pro.js fg tab: one 补帧 card with its switch ("始终在所有
                    // 画质效果之后"), the optical-flow and presentation groups nested
                    // as sub-panels. Backend choices share the node editor's
                    // bridge contract; FSR 4 requests never silently become 3.1.
                    VEyebrow { objectName: "pro-favorites-fg"; visible: root.favBlock("fg"); text: qsTr("补帧"); Layout.topMargin: 2 }
                    ColumnLayout {
                        id: fgCol
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.tab === "fg" || root.favBlock("fg")
                        objectName: "list-fg-group"

                        VAccordion {
                            id: fgCard
                            objectName: "list-fg-card"
                            favoriteKey: "fg.card"
                            readonly property var backendOption: framedoubler.fgBackendChoices.find(o => o.id === framedoubler.fgBackendName)
                            instantExpansion: root.onboardingActive
                            Layout.fillWidth: true
                            glyph: "layers"
                            hue: "#3DDC84"
                            title: qsTr("补帧")
                            summary: qsTr("始终在所有画质效果之后") + (framedoubler.fgEnabled
                                     ? " · " + framedoubler.fgMultiplier + "X " + Support.fgBackendShortLabel(backendOption)
                                     : qsTr(" · 已关闭"))
                            switchObjectName: "list-fg-enabled"
                            switchAvailable: Support.available(framedoubler, "frame-generation")
                            on: framedoubler.fgEnabled
                            onToggled: on => framedoubler.fgEnabled = on
                            open: true

                            VRow {
                                favoriteKey: "fg.backend"
                                helpTopic: "fg"
                                label: qsTr("补帧方式")
                                hint: framedoubler.fgProviderText
                                VSelect {
                                    id: fgBackendSelect
                                    objectName: "list-fg-backend"
                                    options: framedoubler.fgBackendChoices
                                    value: (fgCard.backendOption || options[0] || {}).label || ""
                                    displayValue: Support.fgBackendShortLabel(selectedOption) || value
                                    onPicked: id => framedoubler.fgBackendName = id
                                }
                            }
                            VRow {
                                favoriteKey: "fg.motion"
                                helpTopic: "fg-dlss"
                                label: qsTr("补帧运动来源")
                                visible: framedoubler.fgBackendName !== "vfg"
                                VSeg { objectName: "list-fg-motion"; options: [{id:"0",label:qsTr("零运动")},{id:"1",label:qsTr("光流")}]; current: String(framedoubler.fgMotionSource); onPicked: id => framedoubler.fgMotionSource = Number(id) }
                            }
                            VRow {
                                favoriteKey: "fg.multiplier"
                                helpTopic: "fg-multiplier"
                                label: qsTr("倍率")
                                // 档位与作者原版一致（只有数字档）；自动选择由下方独立开关控制。
                                hint: framedoubler.fgDisplayHint.length > 0 ? framedoubler.fgDisplayHint : framedoubler.fgMaxMultiplier + qsTr("X 为上限")
                                hintColor: framedoubler.fgDisplayHint.length > 0 ? Theme.warn : Theme.t3
                                // 1X turns frame generation off.
                                VSeg {
                                    objectName: "list-fg-multiplier"
                                    options: [{ id: "1", label: "1X" }].concat(framedoubler.fgMultiplierChoices)
                                    current: String(framedoubler.fgMultiplier)
                                    onPicked: id => framedoubler.fgMultiplier = parseInt(id)
                                }
                            }
                            // FrameDoubler: duplicate-frame removal matters for every 30 fps console game, so it
                            // sits right under the multiplier instead of inside the optical-flow group
                            // (user request 2026-11-27).
                            DedupModeRow { id: dedupRow; backend: framedoubler; namePrefix: "list"; favoriteKey: "fg.dedup" }
                            VRow {
                                favoriteKey: "fg.dlss-lite"
                                helpTopic: "fg-dlss"
                                label: qsTr("DLSS 性能模式")
                                visible: framedoubler.fgBackendName === "dlss"
                                enabled: framedoubler.dlssgLiteAvailable
                                opacity: enabled ? 1 : 0.5
                                hint: framedoubler.dlssgLiteHint
                                VSwitch {
                                    objectName: "list-dlssg-lite"
                                    checked: framedoubler.dlssgLite
                                    onToggled: checked => framedoubler.dlssgLite = checked
                                }
                            }
                            VRow {
                                favoriteKey: "fg.vfg-quality"
                                helpTopic: "fg-quality"
                                label: qsTr("VFG 质量")
                                visible: framedoubler.fgBackendName === "vfg"
                                hint: qsTr("高质量更耗时；混合档：每对原帧的中间帧用前一档，其余用后一档")
                                VSelect {
                                    objectName: "list-vfg-quality"
                                    options: [{id:"0",label:qsTr("低")},{id:"1",label:qsTr("中")},{id:"2",label:qsTr("高")},{id:"3",label:qsTr("高+中")},{id:"4",label:qsTr("高+低")},{id:"5",label:qsTr("中+低")}]
                                    value: options[framedoubler.vfgQuality].label
                                    onPicked: id => framedoubler.vfgQuality = Number(id)
                                }
                            }
                            VRow {
                                favoriteKey: "fg.vfg-engine"
                                helpTopic: "fg-quality"
                                label: qsTr("VFG 처리 방식")
                                visible: framedoubler.fgBackendName === "vfg"
                                hint: ![1, 2].includes(framedoubler.vfgQuality) ? qsTr("DirectML + HLSL은 보통과 높음 품질에서 사용할 수 있습니다.")
                                      : !framedoubler.vfgDirectMlAvailable ? qsTr("DirectML 구성 요소가 필요합니다. 현재 CUDA를 사용합니다.")
                                      : framedoubler.vfgDirectMlFallback ? qsTr("DirectML을 시작하지 못해 CUDA로 처리 중입니다.")
                                      : ""
                                VSeg {
                                    objectName: "list-vfg-engine"
                                    options: [{id: "cuda", label: "CUDA"},
                                              {id: "dml", label: "DirectML + HLSL", disabled: !framedoubler.vfgDirectMlAvailable}]
                                    current: framedoubler.vfgDirectMl && framedoubler.vfgDirectMlAvailable && !framedoubler.vfgDirectMlFallback ? "dml" : "cuda"
                                    onPicked: id => framedoubler.vfgDirectMl = id === "dml"
                                }
                            }
                            VRow {
                                favoriteKey: "fg.vfg-flow-res"
                                helpTopic: "fg-quality"
                                label: qsTr("VFG 흐름 해상도")
                                visible: framedoubler.fgBackendName === "vfg" && [1, 3, 5].includes(framedoubler.vfgQuality)
                                hint: qsTr("보통 품질이 움직임을 읽는 해상도 · 높을수록 잔무늬가 선명하고, 1080p는 아주 빠른 화면에 약함")
                                VSeg {
                                    objectName: "list-vfg-flow-resolution"
                                    options: [{id: "540", label: "540p"}, {id: "720", label: "720p"}, {id: "864", label: "864p"}, {id: "1080", label: "1080p"}]
                                    current: String(framedoubler.vfgFlowResolution)
                                    onPicked: id => framedoubler.vfgFlowResolution = Number(id)
                                }
                            }
                            VRow {
                                favoriteKey: "fg.vfg-auto"
                                helpTopic: "fg-quality"
                                label: qsTr("VFG 自动调控")
                                visible: framedoubler.fgBackendName === "vfg"
                                enabled: framedoubler.vfgAutoRegulate
                                    || ((!framedoubler.vfgDirectMl || !framedoubler.vfgDirectMlAvailable || framedoubler.vfgDirectMlFallback)
                                        && (([1, 2].includes(framedoubler.vfgQuality) && framedoubler.fgMultiplier === 2)
                                            || (framedoubler.vfgQuality === 2 && framedoubler.fgMultiplier === 3)))
                                opacity: enabled ? 1 : 0.5
                                hint: framedoubler.fgMultiplier === 3
                                    ? qsTr("높음 3배가 밀리면 높음과 보통을 섞어 3배를 유지합니다. VRAM을 약 2GB 더 씁니다.")
                                    : qsTr("实时采集 2X 时，当前档来不及赶上屏幕刷新，这一对帧就改用下一档，不丢帧也不加延迟。多占约 2 GB 显存，显存不够时不生效")
                                VSwitch {
                                    objectName: "list-vfg-auto-regulate"
                                    checked: framedoubler.vfgAutoRegulate
                                    onToggled: checked => framedoubler.vfgAutoRegulate = checked
                                }
                            }
                            VRow {
                                objectName: "list-fg-anti-flicker-row"
                                favoriteKey: "fg.anti-flicker"
                                helpTopic: "fg-artifacts"
                                label: qsTr("디테일 깜빡임 억제")
                                hint: qsTr("움직이는 풀잎 같은 잔무늬가 생성 프레임에서 어두워지거나 흐려지는 깜빡임을 줄입니다 · 기본 끔")
                                VSwitch {
                                    objectName: "list-fg-anti-flicker"
                                    checked: framedoubler.fgAntiFlicker
                                    onToggled: checked => framedoubler.fgAntiFlicker = checked
                                }
                            }
                            VRow {
                                objectName: "list-fg-auto-multiplier"
                                favoriteKey: "fg.auto-multiplier"
                                helpTopic: "fg-auto"
                                label: qsTr("自动选择倍率")
                                visible: framedoubler.fgAutoMultiplierAvailable
                                hint: framedoubler.fgAutoMultiplierEnabled
                                      ? qsTr("按源帧率和输出上限自动选档；源帧率超过上限时关闭补帧")
                                      : qsTr("关闭时按手动选的倍率 · 默认关闭")
                                hintBelow: framedoubler.fgAutoMultiplierEnabled
                                VSwitch {
                                    checked: framedoubler.fgAutoMultiplierEnabled
                                    onToggled: checked => framedoubler.fgAutoMultiplierEnabled = checked
                                }
                            }
                            VRow {
                                objectName: "list-fg-adaptive"
                                favoriteKey: "fg.adaptive"
                                helpTopic: "fg-auto"
                                label: qsTr("自适应倍率")
                                visible: framedoubler.fgMultiplier > 2 && (framedoubler.fgBackendName === "dlss" || framedoubler.fgBackendName === "vfg")
                                hint: qsTr("把所选倍率当上限，按游戏实时帧率逐对选用最接近目标帧率（输出上限或屏幕刷新率）的倍率，游戏掉帧时输出仍保持平稳；不重建补帧 · 默认关闭")
                                VSwitch {
                                    objectName: "list-fg-adaptive-switch"
                                    checked: framedoubler.fgAdaptive
                                    onToggled: checked => framedoubler.fgAdaptive = checked
                                }
                            }
                            VRow {
                                objectName: "list-pacing-repair"
                                favoriteKey: "fg.pacing-repair"
                                helpTopic: "pacing"
                                label: qsTr("帧节奏修复")
                                hint: qsTr("锁 30 帧但送帧不均（17/50 ms 交替）的主机游戏，补帧前把真实帧排回均匀间隔；只处理能确认是不均匀送帧的情况，最多晚一个采集刷新 · 需自动去重 · 默认关闭")
                                VSwitch {
                                    objectName: "list-pacing-repair-switch"
                                    checked: framedoubler.pacingRepair
                                    onToggled: checked => framedoubler.pacingRepair = checked
                                }
                            }
                            VRow {
                                objectName: "list-hud-lock"
                                favoriteKey: "fg.hud-lock"
                                helpTopic: "fg-hud"
                                label: qsTr("HUD 自动锁定")
                                hint: qsTr("自动找出持续静止且有边缘的像素（文字、准星、血条、小地图），生成帧直接用真实帧的这些像素，减少 HUD 拖影和抖动，不需要画框 · 默认关闭")
                                VSwitch {
                                    objectName: "list-hud-lock-switch"
                                    checked: framedoubler.hudLock
                                    onToggled: checked => framedoubler.hudLock = checked
                                }
                            }
                            // FrameDoubler (from PushFPS, todo P3-2): the still rule (preference fdHudStill, off unless
                            // switched on), beside Live HUD Lock; both run in PushFPS's HUD lock pass.
                            VRow {
                                objectName: "list-fg-hudstill-row"
                                favoriteKey: "fg.hud-still"
                                helpTopic: "fg-hud"
                                label: qsTr("保持 HUD 清晰")
                                hint: framedoubler.preferences.fdHudStill === true ? qsTr("已开启：镜头移动时画面可能变糊，物体边缘可能破碎；出现这种情况请关闭") : qsTr("已关闭：HUD 交给补帧处理")
                                VSwitch {
                                    objectName: "list-fg-hudstill"
                                    checked: framedoubler.preferences.fdHudStill === true
                                    onToggled: checked => framedoubler.setPreference("fdHudStill", checked)
                                }
                            }
                            VRow {
                                id: crosshairHold
                                objectName: "list-fg-crosshair-row"
                                favoriteKey: "fg.crosshair"
                                helpTopic: "fg-hud"
                                label: qsTr("准星保持")
                                readonly property bool on: framedoubler.preferences.fdCrosshairHold === true
                                readonly property bool methodOk: framedoubler.fgBackendName === "vfg" || framedoubler.fgBackendName === "dlss"
                                hint: on && !methodOk ? qsTr("这种补帧方式暂不支持，请换一种补帧方式")
                                    : on && framedoubler.crosshairHoldState === 2 ? qsTr("没能在这台电脑上启动，补帧照常运行（原因见日志）")
                                    : on && framedoubler.crosshairHoldState === 1 ? (framedoubler.crosshairHoldPixels > 0
                                        ? qsTr("正在运行：已找到准星，补出的每一帧里都原样放回")
                                        : qsTr("正在运行：画面中央还没有找到准星（背后的画面动起来才会识别）"))
                                    : on ? qsTr("已开启：有画面播放并且补帧开启后开始运行")
                                    : qsTr("已关闭：画面移动时准星可能闪烁或出现重影")
                                VSwitch {
                                    objectName: "list-fg-crosshair"
                                    checked: crosshairHold.on
                                    onToggled: checked => framedoubler.setPreference("fdCrosshairHold", checked)
                                }
                            }
                            HudProtectControl {
                                objectName: "list-hud-protect"
                                favoriteKey: "fg.hud-protect"
                                helpTopic: "fg-hud"
                                onEditRegionsRequested: root.requestDialog("hud-manual")
                            }
                            VRow {
                                favoriteKey: "fg.edge-aegis"
                                helpTopic: "fg-dlss"
                                label: qsTr("边缘神盾")
                                hint: qsTr("减轻人物边缘的果冻抖动；用于 DLSS 补帧。")
                                VSwitch {
                                    objectName: "list-edge-aegis"
                                    checked: framedoubler.edgeAegis
                                    onToggled: checked => framedoubler.edgeAegis = checked
                                }
                            }
                            VRow {
                                favoriteKey: "fg.flow-quality"
                                helpTopic: "fg-dlss"
                                label: qsTr("运动估算质量")
                                VSeg {
                                    objectName: "list-flow-quality"
                                    options: [{ id: "0", label: qsTr("性能") }, { id: "1", label: qsTr("平衡") }, { id: "2", label: qsTr("质量") }]
                                    current: String(framedoubler.flowQuality)
                                    onPicked: id => framedoubler.flowQuality = Number(id)
                                }
                            }
                            NvidiaLowLatencyEditor { namePrefix: "list"; favoriteKey: "fg.nvidia-low-latency"; helpTopic: "fg-latency" }
                            VRow {
                                visible: !framedoubler.nvidiaLowLatencyAvailable
                                favoriteKey: "fg.low-queue"
                                helpTopic: "fg-latency"
                                label: qsTr("低延迟队列")
                                hint: qsTr("减少处理排队")
                                VSwitch {
                                    objectName: "list-low-queue"
                                    checked: framedoubler.fgLowQueue
                                    onToggled: checked => framedoubler.fgLowQueue = checked
                                }
                            }
                        }
                    }

                    VEyebrow { objectName: "pro-favorites-quality"; visible: root.favBlock("quality"); text: qsTr("画质"); Layout.topMargin: 6 }

                    // --- 画质 -------------------------------------------------
                    ColumnLayout {
                        id: qualityCol
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.tab === "quality" || root.favBlock("quality")

                        // The design builds the inspector from accordion cards, not
                        // flat rows: an icon, a title, a live summary line, a switch
                        // and a chevron, with nested groups inside.
                        VAccordion {
                            objectName: "list-video-denoise"
                            favoriteKey: "quality.denoise"
                            Layout.fillWidth: true
                            glyph: "sparkles"
                            hue: "#62CDB7"
                            title: qsTr("视频降噪")
                            summary: framedoubler.videoDenoiseEnabled ? qsTr("已开启") : qsTr("已关闭")
                            on: !!framedoubler.videoDenoiseEnabled
                            onToggled: checked => framedoubler.videoDenoiseEnabled = checked

                            VideoDenoiseEditor {
                                Layout.fillWidth: true
                                namePrefix: "list-denoise"
                                params: framedoubler.videoDenoiseParams || ({})
                                enabled: !!framedoubler.videoDenoiseEnabled
                                onEdited: (channel, amount) => framedoubler.setVideoDenoiseStrength(channel, amount)
                            }
                        }
                        // Spatial anti-aliasing (#53) runs at source size right after the
                        // input conversion, in front of SR, so jaggies are never enlarged.
                        VAccordion {
                            objectName: "list-anti-alias"
                            favoriteKey: "quality.anti-alias"
                            Layout.fillWidth: true
                            glyph: "type"
                            hue: "#7FD4FF"
                            title: qsTr("抗锯齿")
                            summary: framedoubler.antiAliasEnabled ? framedoubler.antiAliasParams.summary : qsTr("已关闭")
                            on: framedoubler.antiAliasEnabled
                            onToggled: on => framedoubler.antiAliasEnabled = on
                            AntiAliasEditor {
                                Layout.fillWidth: true
                                namePrefix: "list-aa"
                                params: framedoubler.antiAliasParams
                                onEdited: (key, amount) => framedoubler.setAntiAliasParameter(key, amount)
                            }
                        }

                        VAccordion {
                            id: srCard
                            objectName: "list-sr"
                            favoriteKey: "quality.sr"
                            Layout.fillWidth: true
                            glyph: "sparkles"
                            hue: "#4F7BFF"
                            title: qsTr("超分辨率")
                            switchAvailable: Support.available(framedoubler, "sr")
                            summary: !switchAvailable ? Support.reason(framedoubler, "sr") : (framedoubler.srEnabled ? (framedoubler.srBackendChoices?.find(o => o.id === framedoubler.srAlgorithmOf(framedoubler.videoSrQuality))?.label || qsTr("RTX 视频超分")) : qsTr("已关闭"))
                                     + " · " + (deblur ? "1:1" : framedoubler.srTargetLabel)
                                     + (supersampleShown ? "→" + (framedoubler.srOutput === 1 ? qsTr("片源尺寸") : ["", "", "2K", "4K", "5K", "6K", "7K"][framedoubler.srOutput]) : "")
                                     + (dualShown ? "→" + (framedoubler.srPrescale >= 150 ? (framedoubler.srPrescale - 100) + "%" : ["", "720p", "900p", "1080p", "1440p"][framedoubler.srPrescale]) + "→" + ["", "2K", "4K", "8K", "5K", "6K", "7K"][framedoubler.dualSrTargetIndex] : "")
                                     + (rtxVideoSr ? " · " + framedoubler.srQualityLabel(framedoubler.videoSrQuality, false) + (dualShown ? " / " + secondLabel : "")
                                        : dualShown ? " · " + qsTr("第二次 %1").arg(secondLabel) : "")
                            // Base target, then the supersample shrink (RTX Video SR), or the double SR
                            // reduction and second target while double SR is on (any algorithm), then the
                            // tier and the second algorithm. Each kept value is hidden while its mode is off.
                            readonly property bool rtxVideoSr: framedoubler.srAlgorithmOf(framedoubler.videoSrQuality).startsWith("rtx")
                            readonly property bool deblur: framedoubler.srAlgorithmOf(framedoubler.videoSrQuality) === "rtx-deblur"
                            readonly property bool supersampleShown: !deblur && !framedoubler.dualSrEnabled && framedoubler.srOutput > 0 && rtxVideoSr
                            readonly property bool dualShown: !deblur && framedoubler.dualSrEnabled && framedoubler.srPrescale > 0
                            // "高码率 超高" for an RTX family, the algorithm name for DLSS SR / FSR.
                            readonly property string secondLabel: framedoubler.srQualityLabel(framedoubler.dualSrQuality, true)
                                || framedoubler.srBackendChoices?.find(o => o.id === framedoubler.srAlgorithmOf(framedoubler.dualSrQuality))?.label || ""
                            on: framedoubler.srEnabled
                            open: false  // FrameDoubler: collapsed by default (user decision 2026-11-27)
                            onToggled: on => framedoubler.srEnabled = on

                            VRow {
                                label: qsTr("超分算法")
                                VSelect {
                                    objectName: "list-sr-backend"
                                    implicitWidth: 210 // the RTX Video SR family names need more than the default 150
                                    options: framedoubler.srBackendChoices || []
                                    value: options.find(o => o.id === framedoubler.srAlgorithmOf(framedoubler.videoSrQuality))?.label || ""
                                    // Switching between RTX families keeps the tier.
                                    onPicked: id => framedoubler.videoSrQuality = framedoubler.srQualityFor(id, framedoubler.srTierOf(framedoubler.videoSrQuality))
                                }
                            }
                            VRow {
                                label: qsTr("DLSS 模型")
                                hint: qsTr("K 保留原有模型；M、L 为 DLSS 4.5。L 针对较低输入分辨率，实际画质与耗时取决于片源。")
                                // Also the model of a DLSS SR second pass under double SR.
                                visible: framedoubler.videoSrQuality === 0 || (srCard.dualShown && framedoubler.dualSrQuality === 0)
                                enabled: Support.available(framedoubler, "sr0")
                                VSelect {
                                    objectName: "list-dlss-sr-model"
                                    options: framedoubler.dlssSrModelChoices || []
                                    value: options.find(o => o.id === String(framedoubler.dlssSrModel))?.label || ""
                                    onPicked: id => framedoubler.dlssSrModel = Number(id)
                                }
                            }
                            SrStageEditor { Layout.fillWidth: true; namePrefix: "list" }


                        }

                        // RTX Video HDR: SDR -> HDR before frame generation. Runs
                        // only on an HDR display path; the status says why not.
                        VAccordion {
                            id: hdrCard
                            objectName: "list-video-hdr"
                            favoriteKey: "quality.video-hdr"
                            Layout.fillWidth: true
                            glyph: "sun"
                            hue: "#E58BD9"
                            title: "RTX Video HDR"
                            switchAvailable: Support.available(framedoubler, "video-hdr")
                            summary: !switchAvailable ? Support.reason(framedoubler, "video-hdr") : framedoubler.videoHdr ? (framedoubler.videoHdrStatus.length > 0 ? framedoubler.videoHdrStatus : qsTr("已开启")) : qsTr("已关闭")
                            on: framedoubler.videoHdr
                            onToggled: on => framedoubler.videoHdr = on
                            // RTX Video HDR is an SDR -> HDR stage: an HDR source
                            // keeps the native HDR path (and the HDR brightness
                            // management), so there is no "convert HDR sources" switch.
                            Repeater {
                                model: [{key:"contrast",label:qsTr("对比度"),from:0,to:200,def:125},
                                        {key:"saturation",label:qsTr("饱和度"),from:0,to:200,def:75},
                                        {key:"middleGray",label:qsTr("中灰"),from:10,to:100,def:44},
                                        {key:"peakNits",label:qsTr("峰值亮度 (nit)"),from:400,to:2000,def:1000}]
                                delegate: VRow {
                                    required property var modelData
                                    enabled: Support.available(framedoubler, "video-hdr")
                                    opacity: enabled ? 1 : 0.4
                                    label: modelData.label
                                    // modelData.scale turns an integer parameter into a
                                    // readable number (exposure is 1/100 EV); the unit
                                    // lives in the label, so every value stays short
                                    // enough for the rows to line up.
                                    value: modelData.scale
                                        ? (Number(framedoubler.videoHdrParams[modelData.key] ?? modelData.def) / modelData.scale).toFixed(2)
                                        : String(framedoubler.videoHdrParams[modelData.key] ?? "—")
                                    VSlider {
                                        objectName: "list-hdr-" + modelData.key
                                        implicitWidth: 120
                                        valueFromModel: true
                                        resettable: true; defaultValue: modelData.def
                                        from: modelData.from; to: modelData.to
                                        value: framedoubler.videoHdrParams[modelData.key] ?? modelData.def
                                        onMoved: value => framedoubler.setVideoHdrParameter(modelData.key, Math.round(value))
                                    }
                                }
                            }
                        }

                        // .stage: one NR card, its layers inside (pages-pro.js nrStage):
                        // "N 层依次处理 · 每层参数独立", a bar per layer lit when it
                        // runs, the add button at the bottom of the stage.
                        VAccordion {
                            id: nrStage
                            objectName: "list-nr-stage"
                            favoriteKey: "quality.nr"
                            Layout.fillWidth: true
                            glyph: "wand"
                            hue: Theme.accent
                            title: qsTr("NR 画面增强")
                            summary: framedoubler.nrLayers.length > 0 ? framedoubler.nrLayers.length + qsTr(" 层依次处理 · 每层参数独立") : qsTr("未添加 NR 层")
                            // Master switch (field request 2026-10-02): every layer off
                            // at once; on again brings back the layers that were on.
                            enabledSwitch: framedoubler.nrLayers.length > 0
                            switchAvailable: Support.available(framedoubler, "nr")
                            switchObjectName: "list-nr-master"
                            on: framedoubler.nrAnyEnabled
                            bypassed: framedoubler.nrLayers.length > 0 && !framedoubler.nrAnyEnabled
                            strikeBypassed: false
                            onToggled: on => framedoubler.setAllNrEnabled(on)
                            open: false
                            headerActions: [
                                Row {
                                    objectName: "list-nr-count"
                                    spacing: 3
                                    Repeater {
                                        model: framedoubler.nrLayers
                                        delegate: Rectangle {
                                            required property var modelData
                                            width: 14; height: 4; radius: 3
                                            color: modelData.enabled ? Theme.accent : Qt.rgba(1, 1, 1, 0.18)
                                            Behavior on color { ColorAnimation { duration: Theme.d(200) } }
                                        }
                                    }
                                }
                            ]
                            Repeater {
                                // Numeric count preserves delegates during slider edits.
                                model: framedoubler.nrLayers.length
                                delegate: NrLayerCard {
                                    id: layerCard
                                    required property int index
                                    Layout.topMargin: 4
                                    layerData: framedoubler.nrLayers[index]
                                    layerNumber: index + 1
                                    layerCount: framedoubler.nrLayers.length
                                    nrFirst: framedoubler.lowLatency
                                    onEdited: (nodeIndex,key,amount) => framedoubler.setNrLayerParameter(nodeIndex,key,amount)
                                    onEnabledEdited: (nodeIndex,enabled) => framedoubler.setEffectEnabled(nodeIndex,enabled)
                                    onDuplicateRequested: nodeIndex => { root.markPop(layerNumber + 1); root.selectedEffect = framedoubler.duplicateNrLayer(nodeIndex) }
                                    onRemoveRequested: nodeIndex => layerCard.bye(() => framedoubler.removeEffect(nodeIndex))
                                    onOrderEdited: enabled => framedoubler.lowLatency = enabled
                                }
                            }

                            // .addlayer: dashed, inside the stage; list mode adds and
                            // toggles layers, never reorders them.
                            AddLayerButton {
                                objectName: "list-nr-add"
                                full: framedoubler.nrLayers.length >= 4
                                label: qsTr("+  添加 NR 层")
                                note: full ? qsTr("（最多 4 层）") : qsTr("（加在 NR ") + framedoubler.nrLayers.length + qsTr(" 之后 · 最多 4 层）")
                                onAdd: { root.markPop(framedoubler.nrLayers.length + 1); root.selectedEffect = framedoubler.addEffect("nr") }
                            }

                            // FrameDoubler (from PushFPS 4.5.5 FdQuickSetup fine-tuning, todo P3-5): shaping the
                            // change every NR layer makes (pipeline/FdEnhanceShape.h, NrResidualComposite.hlsl).
                            // Each layer's own total / brighten / darken / colour stay in its card above; these six
                            // apply to every layer at once. All at their defaults is the enhancement as it always was.
                            VAccordion {
                                id: nrShape
                                objectName: "list-nr-shape"
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                visible: framedoubler.nrLayers.length > 0
                                title: qsTr("精细调整")
                                glyph: "sliders"; hue: Theme.accent
                                enabledSwitch: false
                                // pref: percent (0~200, 100 = as made; limits 0~100, 0 = none).
                                readonly property var specs: [
                                    { pref: "fdShapeShadows", to: 200, neutral: 100, label: qsTr("暗部"), hint: qsTr("画面暗的部分保留多少 AI 的改动") },
                                    { pref: "fdShapeMidtones", to: 200, neutral: 100, label: qsTr("中间调"), hint: qsTr("画面中等亮度的部分保留多少 AI 的改动") },
                                    { pref: "fdShapeHighlights", to: 200, neutral: 100, label: qsTr("高光"), hint: qsTr("画面亮的部分保留多少 AI 的改动") },
                                    { pref: "fdShapeHue", to: 200, neutral: 100, label: qsTr("色相偏移"), hint: qsTr("AI 改变色相的程度。0% 保持原画的色相") },
                                    { pref: "fdShapeMaxBrighten", to: 100, neutral: 0, label: qsTr("提亮上限"),
                                      hint: qsTr("每个像素最多能被提亮多少（按黑到白的亮度范围算，柔和地限制）。0% 为不限制") },
                                    { pref: "fdShapeMaxDarken", to: 100, neutral: 0, label: qsTr("压暗上限"), hint: qsTr("每个像素最多能被压暗多少。0% 为不限制") }
                                ]
                                function valueOf(f) {
                                    const v = Number(framedoubler.preferences[f.pref])
                                    return framedoubler.preferences[f.pref] === undefined || !isFinite(v) ? f.neutral : Math.max(0, Math.min(f.to, v))
                                }
                                readonly property bool neutral: specs.every(f => valueOf(f) === f.neutral)
                                summary: neutral ? qsTr("默认：AI 的改动保持原样") : qsTr("已调整 AI 的改动")
                                Repeater {
                                    model: nrShape.specs
                                    delegate: VRow {
                                        required property var modelData
                                        objectName: "list-nr-shape-" + modelData.pref
                                        label: modelData.label
                                        hint: modelData.hint
                                        value: modelData.neutral === 0 && nrShape.valueOf(modelData) === 0 ? qsTr("不限制") : nrShape.valueOf(modelData) + "%"
                                        VSlider {
                                            implicitWidth: 150
                                            from: 0; to: modelData.to; stepSize: 1
                                            valueFromModel: true
                                            value: nrShape.valueOf(modelData)
                                            resettable: true; defaultValue: modelData.neutral
                                            onMoved: v => framedoubler.setPreference(modelData.pref, Math.round(v))
                                        }
                                    }
                                }
                                VButton {
                                    objectName: "list-nr-shape-reset"
                                    Layout.alignment: Qt.AlignRight
                                    visible: !nrShape.neutral
                                    ghost: true
                                    text: qsTr("重置")
                                    onClicked: { for (const f of nrShape.specs) framedoubler.setPreference(f.pref, f.neutral) }
                                }
                            }

                            // Global NR options sit inside the NR stage, beside its layers
                            // (field request 2026-11-07): each runs once over the whole stack.
                            // Stage-5 output stabiliser. Global, not per-layer: it
                            // runs once after the whole NR stack. Default off, and
                            // off means the pass is never even dispatched.
                            VAccordion {
                                objectName: "list-output-stabiliser"
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                title: qsTr("输出稳定器 · 抗闪烁")
                                glyph: "shield"; hue: Theme.accent
                                summary: framedoubler.nrHoldStrength > 0
                                         ? qsTr("已开启 · 强度 ") + Math.round(framedoubler.nrHoldStrength * 100) + "%"
                                         : qsTr("默认关闭 · 只稳住没变化的画面，动的地方不拖影")
                                on: framedoubler.nrHoldStrength > 0
                                onToggled: on => framedoubler.nrHoldStrength = on ? 0.8 : 0
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("比较源画面与上一帧：没有明显变化的像素沿用上一帧输出，明显变化的位置直接用新结果。") +
                                          qsTr("不重投影、不用光流，所以运动区域不会拖影。放在最后一层 NR 之后、超分与补帧之前。")
                                    wrapMode: Text.WordWrap
                                    color: Theme.t3
                                    font.family: Theme.fontUi; font.pixelSize: 11
                                }
                                VRow {
                                    label: qsTr("稳定强度")
                                    hint: qsTr("越高越稳，过高会显得发闷")
                                    visible: framedoubler.nrHoldStrength > 0
                                    value: Math.round(framedoubler.nrHoldStrength * 100) + "%"
                                    VSlider {
                                        objectName: "list-hold-strength"
                                        implicitWidth: 110
                                        from: 0.1; to: 1.0; inputScale: 100
                                        value: framedoubler.nrHoldStrength
                                        onMoved: value => framedoubler.nrHoldStrength = value
                                    }
                                }
                                VRow {
                                    label: qsTr("变化容差")
                                    hint: qsTr("越小越敏感，越大稳得越多")
                                    visible: framedoubler.nrHoldStrength > 0
                                    value: Number(framedoubler.nrHoldTolerance).toFixed(3)
                                    VSlider {
                                        objectName: "list-hold-tolerance"
                                        implicitWidth: 110
                                        inputDecimals: 3
                                        from: 0.005; to: 0.10
                                        value: framedoubler.nrHoldTolerance
                                        onMoved: value => framedoubler.nrHoldTolerance = value
                                    }
                                }
                            }

                            // NR inference reuse (src/pipeline/NrReuse.h). Global like the
                            // stabiliser and realtime preview only; default off, and off
                            // builds no reuse pass at all.
                            VAccordion {
                                objectName: "list-nr-reuse"
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                title: qsTr("NR 自动推理复用")
                                glyph: "zap"; hue: Theme.accent
                                summary: framedoubler.nrReuseMode === 0
                                         ? qsTr("默认关闭 · 跟不上时让部分帧沿用上一帧的 NR 结果")
                                         : framedoubler.nrReuseStatus.length > 0 ? framedoubler.nrReuseStatus
                                         : framedoubler.nrReuseMode === 1 ? qsTr("已开启 · 自动")
                                         : qsTr("已开启 · 每 ") + framedoubler.nrReuseMode + qsTr(" 帧复用 1 帧")
                                on: framedoubler.nrReuseMode !== 0
                                onToggled: on => framedoubler.nrReuseMode = on ? 1 : 0
                                Text {
                                    Layout.fillWidth: true
                                    text: qsTr("只在实时预览生效：被复用的帧不跑 NR 推理，改用上一帧的 NR 变化按光流对齐后叠加，下一帧一定重新推理；对不齐的地方显示原画面。") +
                                          qsTr("导出、暂停单帧和图片照常逐帧完整推理。目前支持英伟达 NR、SDR 和列表模式。")
                                    wrapMode: Text.WordWrap
                                    color: Theme.t3
                                    font.family: Theme.fontUi; font.pixelSize: 11
                                }
                                VRow {
                                    label: qsTr("复用方式")
                                    hint: qsTr("自动：只在跟不上时复用，最多每 2 帧复用 1 帧；手动：固定比例")
                                    visible: framedoubler.nrReuseMode !== 0
                                    VSelect {
                                        objectName: "list-nr-reuse-mode"
                                        implicitWidth: 210
                                        options: [
                                            { id: "1", label: qsTr("自动") },
                                            { id: "2", label: qsTr("手动 1/2 · 每 2 帧复用 1 帧") },
                                            { id: "3", label: qsTr("手动 1/3 · 每 3 帧复用 1 帧") },
                                            { id: "4", label: qsTr("手动 1/4 · 每 4 帧复用 1 帧") }
                                        ]
                                        value: (options.find(o => o.id === String(framedoubler.nrReuseMode)) || options[0]).label
                                        onPicked: id => framedoubler.nrReuseMode = Number(id)
                                    }
                                }
                            }

                            VAccordion {
                                objectName: "list-global-protection"
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                title: qsTr("NR 全局保护区域")
                                glyph: "shield"; hue: Theme.accent
                                summary: qsTr("区域内排除所有 NR 层")
                                on: framedoubler.protectionEnabled
                                onToggled: on=>framedoubler.protectionEnabled=on
                                MaskEditor { namePrefix: "list-protection" }
                            }
                        }

                        VAccordion {
                            objectName: "list-effect-exclusion"
                            favoriteKey: "quality.exclusion"
                            Layout.fillWidth: true
                            title: qsTr("全效果剔除")
                            glyph: "shield"; hue: Theme.accent
                            summary: qsTr("区域内恢复原始画面与帧率")
                            on: framedoubler.exclusionState.enabled===true
                            onToggled: on=>framedoubler.setMaskEnabled(true,on)
                            // FrameDoubler (from PushFPS, todo P3-2): find the HUD automatically or start from a game preset.
                            RowLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 8
                                spacing: 6
                                VButton { objectName: "list-exclusion-hud"; text: qsTr("调整 HUD 区域"); iconName: "scan"; onClicked: framedoubler.navigate("hud") }
                                VButton { objectName: "list-exclusion-games"; text: qsTr("游戏预设"); iconName: "gamepad"; ghost: true; onClicked: framedoubler.navigate("games") }
                                Item { Layout.fillWidth: true }
                            }
                            MaskEditor { allEffects: true; namePrefix: "list-exclusion" }
                        }

                        // Beauty: face restore and skin smoothing, after the whole NR group
                        // (and its protection). Layers run in order; one face detection
                        // serves all of them.
                        VAccordion {
                            id: beautyStage
                            objectName: "list-beauty-stage"
                            favoriteKey: "quality.beauty"
                            Layout.fillWidth: true
                            glyph: "heart"
                            hue: "#FF8FBF"
                            title: qsTr("美颜")
                            summary: framedoubler.beautyLayers.length === 0 ? qsTr("未添加美颜层 · 人脸原画保护与磨皮")
                                     : !framedoubler.beautyAnyEnabled ? qsTr("已关闭")
                                     : framedoubler.beautyStatus.length > 0 ? framedoubler.beautyStatus
                                     : framedoubler.beautyLayers.length + qsTr(" 层依次处理")
                            enabledSwitch: framedoubler.beautyLayers.length > 0
                            switchObjectName: "list-beauty-master"
                            on: framedoubler.beautyAnyEnabled
                            bypassed: framedoubler.beautyLayers.length > 0 && !framedoubler.beautyAnyEnabled
                            onToggled: on => framedoubler.setAllBeautyEnabled(on)
                            headerActions: VTag { text: qsTr("实验"); kind: "exp" }
                            Repeater {
                                model: framedoubler.beautyLayers.length
                                delegate: BeautyLayerCard {
                                    id: beautyCard
                                    required property int index
                                    Layout.topMargin: 4
                                    layerData: framedoubler.beautyLayers[index]
                                    layerNumber: index + 1
                                }
                            }
                            AddLayerButton {
                                objectName: "list-beauty-add"
                                full: framedoubler.beautyLayers.length >= 6
                                label: qsTr("+  添加美颜层")
                                note: full ? qsTr("（最多 6 层）") : qsTr("（新层默认关闭 · 最多 6 层）")
                                onAdd: { root.markBeautyPop(framedoubler.beautyLayers.length + 1); root.selectedEffect = framedoubler.addEffect("beauty") }
                            }
                            // The detection every layer shares, drawn once for the group.
                            BeautyEditor {
                                id: beautyDetectionPanel
                                Layout.fillWidth: true
                                Layout.topMargin: 4
                                visible: framedoubler.beautyLayers.length > 0
                                namePrefix: "list-beauty-detection"
                                // Only the detection rows: no layer's values here.
                                params: ({})
                                detection: framedoubler.beautyDetection
                                status: framedoubler.beautyStatus
                                detectionOnly: true
                                onDetectionEdited: (key, amount) => framedoubler.setBeautyDetection(key, amount)
                            }
                        }

                        // A refused edit explains itself here rather than in a modal.
                        Text {
                            Layout.fillWidth: true
                            visible: !framedoubler.chainValid && root.tab !== "fav"
                            text: framedoubler.chainError
                            color: Theme.err
                            font.family: Theme.fontUi
                            font.pixelSize: Theme.fsSmall
                            wrapMode: Text.WordWrap
                        }
                    }

                    // --- 色彩 -------------------------------------------------
                    // The same real-instance editor is used by the node inspector.
                    VEyebrow { objectName: "pro-favorites-color"; visible: root.favBlock("color"); text: qsTr("色彩"); Layout.topMargin: 6 }
                    ColourPanel {
                        id: colourPanel
                        Layout.fillWidth: true
                        visible: root.tab === "color" || root.favBlock("color")
                        api: framedoubler
                    }

                    // --- 声音 -------------------------------------------------
                    VEyebrow { objectName: "pro-favorites-audio"; visible: root.favBlock("audio"); text: qsTr("声音"); Layout.topMargin: 6 }
                    ProAudioPanel {
                        id: audioCol
                        Layout.fillWidth: true
                        visible: root.tab === "audio" || root.favBlock("audio")
                    }

                    // --- 显示 -------------------------------------------------
                    VEyebrow { objectName: "pro-favorites-display"; visible: root.favBlock("display"); text: qsTr("显示"); Layout.topMargin: 6 }
                    ProDisplayPanel {
                        id: displayCol
                        Layout.fillWidth: true
                        visible: root.tab === "display" || root.favBlock("display")
                    }

                    Item { Layout.preferredHeight: 12 }
                }
            }

            // .insp-foot
            RowLayout {
                objectName: "pro-inspector-footer"
                Layout.fillWidth: true
                Layout.margins: insp.height < 240 ? 6 : 10
                spacing: 8
                VDot {
                    Layout.alignment: Qt.AlignTop; Layout.topMargin: 5
                    off: !framedoubler.running && !framedoubler.failed
                    warn: framedoubler.captureStateLevel === "warn"
                    err: framedoubler.failed
                }
                Text {
                    id: inspectorStatus
                    objectName: "pro-inspector-status"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: framedoubler.statusText
                    color: Theme.t2
                    font.family: Theme.fontUi
                    font.pixelSize: Theme.fsSmall
                    wrapMode: Text.Wrap
                    maximumLineCount: insp.height < 240 ? 1 : 4
                    elide: Text.ElideRight
                    HoverHandler { id: inspectorStatusHover }
                    ToolTip.visible: inspectorStatusHover.hovered && inspectorStatus.truncated
                    ToolTip.text: inspectorStatus.text
                }
                VButton {
                    objectName: "pro-reset-current-page"
                    Layout.alignment: Qt.AlignTop
                    ghost: true
                    text: qsTr("重置本页")
                    onClicked: framedoubler.resetCurrentPage()
                }
            }
        }
    }

    // Test hook (--menu, motion probe "menu"): open a header menu from its button.
    function openTestMenu(name) {
        if (name === "source") sourceMenu.openAt(sourceBtn, "down")
        else if (name === "preset") presetMenu.openAt(presetBtn, "down")
    }
    readonly property real testMenuScale: sourceMenu.motionScale

    PlayerAudioMenu {
        id: proAudioMenu
        objectName: "pro-audio-menu"
        backend: framedoubler
        onSettingsRequested: root.requestDialog("audio")
    }
    // pages-pro.js data-srcbtn: the open source first (checked), then the ways in.
    VMenu {
        id: orderMenu
        objectName: "pro-processing-menu"
        title: qsTr("处理顺序") + "   ·   " + qsTr("点击定位")
        onPicked: (index, option) => root.locateNode(option.stage)
    }
    VMenu {
        id: sourceMenu
        title: qsTr("片源")
        items: (framedoubler.sourceName.length > 0
                ? [{ label: (framedoubler.isCapture ? qsTr("采集卡 · ") : "") + framedoubler.sourceName, note: framedoubler.sourceSummary,
                     checked: true, icon: "video", act: "" }] : [])
            .concat([{ label: qsTr("采集卡…"), icon: "video", act: "capture" }])
        onPicked: (i, o) => {
            if (false) {}
            else if (o.act === "capture") framedoubler.openCaptureDialog()
        }
    }
    // The design puts 另存为 / 管理 in the professional page's preset menu.
    // presets.js VY.presetMenu(app, anchor, 'list').
    VMenu {
        id: presetMenu
        title: qsTr("预设")
        items: framedoubler.presets.filter(p => !p.nodeMode)
            .map(p => ({ label: p.name, note: p.note, checked: p.name === framedoubler.currentPresetName,
                         tag: p.builtin ? qsTr("内置") : "", preset: p.index }))
            .concat([{ sep: true },
                     { label: qsTr("把当前设置另存为预设…"), icon: "plus", act: "save" },
                     { label: qsTr("管理预设…"), note: qsTr("重命名 · 复制 · 删除"), icon: "settings", act: "manage" }])
        onPicked: (i, o) => {
            if (o.act) root.requestDialog(o.act)
            else framedoubler.applyPresetIndex(o.preset)
        }
    }

    // pages-pro.js layer "更多": copy as a new layer, back to defaults, remove.
    VMenu {
        id: nrLayerMenu
        objectName: "nr-layer-menu"
        property Item layer: null
        title: layer ? qsTr("NR 层 ") + layer.layerNumber : ""
        items: layer ? [
            { label: qsTr("复制为新层"), icon: "dup", act: "dup", disabled: framedoubler.nrLayers.length >= 4 },
            { label: qsTr("恢复默认"), icon: "reset", act: "reset" },
            { label: qsTr("删除这一层"), icon: "trash", act: "del", disabled: framedoubler.nrLayers.length <= 1 }
        ] : []
        onPicked: (i, o) => {
            const card = layer
            if (!card) return
            const nodeIndex = card.layerData.index
            if (o.act === "dup") { root.markPop(card.layerNumber + 1); root.selectedEffect = framedoubler.duplicateNrLayer(nodeIndex) }
            else if (o.act === "reset") framedoubler.resetNrLayer(nodeIndex)
            else if (o.act === "del") card.bye(() => framedoubler.removeEffect(nodeIndex))
        }
    }

    // A beauty layer's "更多": copy, move within the group, back to defaults, remove.
    VMenu {
        id: beautyLayerMenu
        objectName: "beauty-layer-menu"
        property Item layer: null
        title: layer ? qsTr("美颜层 ") + layer.layerNumber : ""
        items: layer ? [
            { label: qsTr("复制为新层"), icon: "dup", act: "dup", disabled: framedoubler.beautyLayers.length >= 6 },
            { label: qsTr("上移"), icon: "left", act: "up", disabled: layer.layerNumber <= 1 },
            { label: qsTr("下移"), icon: "right", act: "down", disabled: layer.layerNumber >= framedoubler.beautyLayers.length },
            { label: qsTr("恢复默认"), icon: "reset", act: "reset" },
            { label: qsTr("删除这一层"), icon: "trash", act: "del" }
        ] : []
        onPicked: (i, o) => {
            const card = layer
            if (!card) return
            const nodeIndex = card.layerData.index
            if (o.act === "dup") { root.markBeautyPop(card.layerNumber + 1); root.selectedEffect = framedoubler.duplicateBeautyLayer(nodeIndex) }
            else if (o.act === "up") framedoubler.moveBeautyLayer(nodeIndex, -1)
            else if (o.act === "down") framedoubler.moveBeautyLayer(nodeIndex, 1)
            else if (o.act === "reset") framedoubler.resetBeautyLayer(nodeIndex)
            // Let the model remove the card only after acceptance; a fade also
            // hides a retained layer when the engine refuses deletion.
            else if (o.act === "del") framedoubler.removeEffect(nodeIndex)
        }
    }

    // [data-in] entrance order from pages-pro.js.
    VRise { id: headRise; target: head; d: 0 }
    readonly property alias probeRise: headRise
    VRise { target: vwrap; d: 1 }
    VRise { target: meter1; d: 2 }
    VRise { target: meter2; d: 3 }
    VRise { target: meter3; d: 4 }
    VRise { target: insp; d: 2 }
}
