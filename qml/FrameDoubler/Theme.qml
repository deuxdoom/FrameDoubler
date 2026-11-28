// FrameDoubler: Sunset and Classic share the Slate and Signal Orange tokens
// in assets/brand/design-tokens.json. Sunset warms the surfaces and accent (2026-11-27).
pragma Singleton
import QtQuick

QtObject {
    // --- palette ------------------------------------------------------------
    property string paletteName: "sunset"
    // Existing profiles with the former "dusk" key also use Sunset.
    readonly property bool sunset: paletteName !== "classic"

    // --- surfaces (app.css .vy) -------------------------------------------
    readonly property color card: sunset ? "#1B1C20" : "#161B1F"
    readonly property color card2: sunset ? "#222329" : "#1C2227"
    readonly property color card3: sunset ? "#2C2C33" : "#242B31"
    readonly property color popover: card2
    readonly property color dialog: card
    readonly property color stroke: sunset ? Qt.rgba(1, 0.85, 0.77, 0.10) : Qt.rgba(1, 1, 1, 0.07)
    readonly property color stroke2: sunset ? Qt.rgba(1, 0.85, 0.77, 0.17) : Qt.rgba(1, 1, 1, 0.13)
    readonly property color bgOuter: sunset ? "#111216" : "#0B0E10"
    readonly property color bgMid: sunset ? "#19171B" : "#0F1316"
    readonly property color bgInner: sunset ? "#251D20" : "#151A1E"
    readonly property color videoBlack: "#000000"
    // FrameDoubler: tokens the dialogs ported from PushFPS use (todo P3). ink(a): the interface's ink (white on
    // this dark theme) at opacity a; onVideo: text drawn over the picture.
    function ink(a) { return Qt.rgba(1, 1, 1, Math.min(1, a)) }
    readonly property color onVideo: "#FFFFFF"
    // Tint the dark neutrals used by the cinema pill and dock.
    function shade(r, g, b, a) {
        const alpha = a === undefined ? 1 : a
        return sunset ? Qt.rgba(Math.min(255, r + 5) / 255, Math.min(255, g + 2) / 255, b / 255, alpha)
                      : Qt.rgba(r / 255, g / 255, b / 255, alpha)
    }

    // --- text -------------------------------------------------------------
    readonly property color t1: "#F3F1EB"
    readonly property color t2: sunset ? "#BBB5B7" : "#A6B1B8"
    readonly property color t3: sunset ? "#96909A" : "#74818A"

    // --- accent and state -------------------------------------------------
    property string accentName: "orange"
    readonly property bool accentWhite: accentName === "white"
    readonly property color accent: accentWhite ? (sunset ? "#FFF5EF" : "#F3F3F5") : (sunset ? "#FF8C60" : "#FF6B3D")
    readonly property color accentInk: accentWhite ? "#0B0B0E" : "#14181B"
    readonly property color accentSoft: accentWhite ? Qt.rgba(1, 1, 1, 0.1)
                                      : Qt.rgba(accent.r, accent.g, accent.b, 0.14)
    readonly property color accentGlow: Qt.rgba(accent.r, accent.g, accent.b, 0.35)
    readonly property bool accentGradient: sunset && !accentWhite
    readonly property color accentFrom: "#FFB681"
    readonly property color accentTo: "#FF784A"
    readonly property color accentFar: "#FF6B3D"
    // Settings → Appearance → Background gradient: 0 off, 1 light, 2 medium.
    property int backdropLevel: 1
    readonly property string backdropImage: (sunset ? "backdrop-sunset" : "backdrop") + (backdropLevel === 2 ? "-strong" : "") + ".png"
    readonly property string logoImage: "fd-logo.png"
    readonly property real wordmarkAspect: 304.66 / 34.612  // fd-wordmark.svg viewBox
    readonly property color ok: "#8DD9AB"
    readonly property color okGlow: Qt.rgba(ok.r, ok.g, ok.b, 0.16)
    readonly property color warn: "#F4BD83"
    readonly property color warnGlow: Qt.rgba(0.957, 0.741, 0.514, 0.16)
    readonly property color err: "#FF8E89"
    readonly property color errGlow: Qt.rgba(1, 0.557, 0.537, 0.16)
    readonly property color exp: "#B79BFF"
    readonly property color expSoft: Qt.rgba(0.718, 0.608, 1.0, 0.14)

    // --- geometry (--r-win / --r-card / --r-ctl) --------------------------
    // The window radius is 8px, small, because Windows' own default is small.
    // The video surface is NEVER rounded: .video in the prototype carries
    // border-radius:0!important because rounding crops the picture.
    readonly property int rWindow: 8
    readonly property int rCard: 12
    readonly property int rCtl: 8

    // --- motion (--spring / --spring-soft / --out) ------------------------
    // easing.bezierCurve takes whole cubic segments, six numbers each
    // [c1x, c1y, c2x, c2y, endX, endY], the last one ending at (1, 1). Any other
    // length is rejected and the animation silently runs linear (G0.5/G0.6 caught
    // the old four-number curves doing exactly that).
    // --spring and --spring-soft are CSS linear() functions: straight lines between
    // stops. A cubic with its control points at 1/3 and 2/3 of a line is that line,
    // so each stop becomes one segment and the curve matches the design exactly,
    // overshoot included. Stops without a position are spread evenly, as in CSS.
    // At most 10 segments: Qt 6.8.3 corrupts the heap when a BezierSpline curve of
    // 11+ segments is destroyed (reproduced in C++ with no QML, G1.1). --spring has
    // 12, so its 1.035@28.4% and .998@38.5% stops are dropped; the remaining line
    // stays within 0.007 of the design curve (framedoubler_qml_easing_tests checks 0.01).
    // Reduced motion (the design's .vy.reduced: every transition and animation at
    // 0s). Main.qml binds it to the saved setting or the --reduced-motion switch;
    // every duration in the app goes through d(), so one flag covers all of them.
    // Endless animations also stop on it: a zero-length loop would spin.
    property bool reduced: false
    function d(ms) { return reduced ? 0 : ms }

    readonly property int durFast: 150
    readonly property int durNormal: 240
    readonly property int durSlow: 450
    function linearEasing(stops) {
        var out = []
        for (var i = 1; i < stops.length; ++i) {
            var a = stops[i - 1], b = stops[i]
            out.push(a[0] + (b[0] - a[0]) / 3, a[1] + (b[1] - a[1]) / 3,
                     a[0] + (b[0] - a[0]) * 2 / 3, a[1] + (b[1] - a[1]) * 2 / 3,
                     b[0], b[1])
        }
        return out
    }
    // linear(0,.009,.035 2.1%,.141 4.4%,.723 12.9%,.938 16.7%,1.017 20.2%,1.043 24%,
    //        1.035 28.4%,.998 38.5%,.99 44.1%,1.001 60.7%,1)
    readonly property var spring: linearEasing([
        [0, 0], [0.0105, 0.009], [0.021, 0.035], [0.044, 0.141], [0.129, 0.723],
        [0.167, 0.938], [0.202, 1.017], [0.24, 1.043],
        [0.441, 0.99], [0.607, 1.001], [1, 1]])
    // linear(0,.02,.08 3.2%,.3 7.5%,.84 17%,1.01 25%,1.025 31%,1.004 45%,1)
    readonly property var springSoft: linearEasing([
        [0, 0], [0.016, 0.02], [0.032, 0.08], [0.075, 0.3], [0.17, 0.84],
        [0.25, 1.01], [0.31, 1.025], [0.45, 1.004], [1, 1]])
    // cubic-bezier(.2,.8,.2,1)
    readonly property var easeOut: [0.2, 0.8, 0.2, 1.0, 1.0, 1.0]

    // --- type (--f-ui / --f-mono and the .h1/.h2/.h3 scale) ---------------
    // --f-ui is "Geist", "Noto Sans SC", ...: Geist is not on this machine (D4), so
    // the design's own second choice, which is also what Edge rendered the reference
    // with. Noto Sans SC ships as a variable font; Qt 6.8.3 maps font.weight 600 to a
    // thin instance of it (500 and 700 are fine), so every DemiBold also sets the wght
    // axis directly (G1.3, tmp/.../min/Font.qml).
    // Per interface language (Qt.uiLanguage, set by the bridge): Japanese kana and kanji
    // and Traditional characters read best in their own Windows UI fonts.
    // Korean uses Windows' Hangul UI font instead of Simplified Chinese glyph fallback.
    readonly property string fontUi: Qt.uiLanguage === "ja" ? "Yu Gothic UI"
                                   : Qt.uiLanguage === "ko" ? "Malgun Gothic"
                                   : Qt.uiLanguage === "zh-TW" ? "Microsoft JhengHei UI"
                                   : Qt.uiLanguage.startsWith("zh") ? "Noto Sans SC" : "Segoe UI"
    readonly property var axesDemiBold: ({ "wght": 600 })
    // 500: the design's .seek .peek time strip is `font: 500 11px/1 var(--f-mono)`.
    // Same reason as DemiBold - 600 lands on a thin instance, so the axis is set
    // explicitly rather than left to font.weight.
    readonly property var axesMedium: ({ "wght": 500 })
    readonly property string fontMono: "Consolas"
    readonly property real fsEyebrow: 11
    readonly property real fsSmall: 11.5
    readonly property real fsBody: 12.5
    readonly property real fsH3: 15
    readonly property real fsH2: 18
    readonly property real fsH1: 26

    // --- component metrics from the CSS -----------------------------------
    readonly property int ctlHeight: 32      // .btn / .pill
    readonly property int rowMinHeight: 38   // .row
    readonly property int switchWidth: 34    // .sw
    readonly property int switchHeight: 20
    readonly property int switchKnob: 14
    readonly property int sliderKnob: 13
    readonly property int tagHeight: 20
    readonly property int dialogWidth: 640
    readonly property int popoverMinWidth: 220
}
