// Dialog routing and scrim. Each dialog owns its own editable content.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: host
    // Compatibility type used by the professional and node views.
    component VTextField: DialogTextField {}
    anchors.fill: parent
    z: 100

    property string dialog: ""
    property Item focusBeforeOpen: null
    property string dialogBeforeHelp: ""
    property Item focusBeforeHelp: null
    property bool onboardingActive: false
    readonly property alias captureSettings: captureDialog
    readonly property bool captureGuideOpen: captureGuide.visible
    onDialogChanged: {
        if (dialog !== "capture") {
            legacyCapturePicker.close()
            captureGuide.close()
        }
    }

    function open(key) {
        if (!host.dialog && host.Window.window) focusBeforeOpen = host.Window.window.activeFocusItem
        for (let i = 0; i < host.children.length; ++i) {
            const child = host.children[i]
            if (child.lazyKey === key && !child.active) child.active = true
        }
        if (key === "save") saveDialog.resetForOpen()
        if (key === "manage") manageDialog.feedback = ""
        framedoubler.logUi("ui-dialog", "open " + key + " (was " + (host.dialog || "none") + ")")
        host.dialog = key
    }
    function close() {
        if (dialog === "help" && dialogBeforeHelp !== "") {
            const previous = focusBeforeHelp
            dialog = dialogBeforeHelp
            dialogBeforeHelp = ""
            focusBeforeHelp = null
            Qt.callLater(() => { if (previous && previous.visible && previous.enabled) previous.forceActiveFocus() })
            return
        }
        const previous = focusBeforeOpen
        focusBeforeOpen = null
        host.dialog = ""
        Qt.callLater(() => { if (!host.dialog && previous && previous.visible && previous.enabled) previous.forceActiveFocus() })
    }

    function openHelp(topicId = "") {
        if (dialog !== "help") {
            dialogBeforeHelp = dialog
            focusBeforeHelp = dialog ? host.Window.window?.activeFocusItem ?? null : null
            open("help")
        }
        if (topicId.length > 0) helpLoader.item.openTopic(topicId)
    }
    function openHelpFeature(destination) {
        dialogBeforeHelp = ""
        focusBeforeHelp = null
        close()
        helpFeatureRequested(destination)
    }

    signal startScreen()
    signal helpFeatureRequested(var destination)

    CaptureGuideDialog { id: captureGuide }

    CaptureLegacyPicker {
        id: legacyCapturePicker
        formats: visible ? framedoubler.captureFormats : []
        selectedKey: framedoubler.captureFormatKey
        onSelected: key => { if (!framedoubler.captureQueryBusy) framedoubler.captureFormatKey = key }
    }
    Connections {
        target: framedoubler
        function onCaptureChanged() { if (framedoubler.captureQueryBusy) legacyCapturePicker.close() }
    }

    // Scrim (M16): the design dims the page behind the dialog, opacity .2s linear.
    // The native video window cannot be dimmed from QML; only the dialog panel is cut
    // out of it (videoCover below), so the picture beside the dialog stays undimmed.
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.55)
        opacity: host.dialog !== "" && !host.onboardingActive ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Theme.d(200) } }
        TapHandler { onTapped: host.close() }
    }
    // For the motion probe: the open dialog's scale.
    property real motionScale: 1

    // --- shared chrome ----------------------------------------------------

    // --- 采集卡 -----------------------------------------------------------
    // The 1.4.4 capture panel, in the new design: device details and formats are
    // queried asynchronously, only an explicitly chosen audio input is opened,
    // and the choice is remembered for "继续上次采集". Resolution, frame rate and
    // pixel format are three views of that one saved format key.
    CaptureSourceDialog {
        id: captureDialog
        dialogHost: host
        onboardingActive: host.onboardingActive
        legacyPicker: legacyCapturePicker
        onGuideRequested: captureGuide.open()
    }

    // --- 音频设置 ---------------------------------------------------------
    AudioSettingsDialog {
        dialogHost: host
    }

    // --- 另存为预设 -------------------------------------------------------
    // The design lists every part that will be saved before asking for a name, so
    // the user can see what they are about to store.
    SavePresetDialog {
        id: saveDialog
        dialogHost: host
    }

    // --- 管理预设 ---------------------------------------------------------
    ManagePresetsDialog {
        id: manageDialog
        dialogHost: host
    }

    // --- FrameDoubler, ported from PushFPS (todo P3-2): game presets and HUD protection --------
    // Made on first open() (before the key is set, so `shown` still changes). The optimiser stays eager:
    // it restores an interrupted run at start.
    component LazyDialog: Loader {
        required property string lazyKey
        active: false
    }
    LazyDialog { id: helpLoader; lazyKey: "help"; sourceComponent: Component { FdHelpDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "games"; sourceComponent: Component { FdGamePresetsDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "hud"; sourceComponent: Component { FdHudDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "capturetools"; sourceComponent: Component { FdCaptureToolsDialog { dialogHost: host } } }
    FdOptimizeDialog { dialogHost: host }
    LazyDialog { lazyKey: "diagnose"; sourceComponent: Component { FdDiagnoseDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "qualitytest"; sourceComponent: Component { FdQualityTestDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "latencyguide"; sourceComponent: Component { FdLatencyGuideDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "record"; sourceComponent: Component { FdRecordingSetupDialog { dialogHost: host } } }
    LazyDialog { lazyKey: "archive"; sourceComponent: Component { FdCaptureArchiveDialog { dialogHost: host } } }
    // FrameDoubler (from PushFPS, todo P3-5): the microphone's filters, opened from 설정 → 녹화 → 소리.
    LazyDialog { lazyKey: "micfilters"; sourceComponent: Component { FdMicFiltersDialog { dialogHost: host } } }
    // FrameDoubler (from PushFPS, todo P3-6): the quick setup, opened from Professional mode's header.
    LazyDialog { lazyKey: "quick"; sourceComponent: Component { FdQuickSetupDialog { dialogHost: host } } }
    // FrameDoubler (user request 2026-11-27): the update popup (update or skip).
    LazyDialog { lazyKey: "update"; sourceComponent: Component { FdUpdateDialog { dialogHost: host } } }

    // --- small building blocks the design's dialogs use --------------------

}
