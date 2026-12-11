import QtQuick

Item {
    id: root
    required property var controller
    property bool gameSub: true
    property string displayMode: "translated"
    property string captionPosition: "bottom"
    property string captionLayout: "channels"
    property string captionStyle: "outline"
    property int backgroundOpacity: 50
    property int captionSize: 0
    property var supplementalLines: []
    readonly property bool grouped: captionLayout === "center"
    property bool channelHud: gameSub && !grouped
    readonly property bool showPolice: framedoubler.preferences.gameSubShowPolice !== false
    readonly property bool showRadio: framedoubler.preferences.gameSubShowRadio !== false
    readonly property bool showNpc: framedoubler.preferences.gameSubShowNpc !== false
    readonly property var protectedRegions: (framedoubler.protectionEnabled ? framedoubler.protectionRegions : [])
        .concat(framedoubler.exclusionState.enabled ? framedoubler.exclusionState.regions : [])
    readonly property int sizeIndex: Math.max(-1, Math.min(2, captionSize)) + 1
    readonly property real captionFont: gameSub ? Math.max([9, 11, 13, 15][sizeIndex], height * [20, 26, 32, 40][sizeIndex] / 1080)
        : Math.max(15, height * 0.048) * [0.70, 0.84, 1, 1.16][sizeIndex]
    readonly property int sideFont: Math.round(captionFont * 0.90)
    readonly property real margin: Math.max(8, height * 0.045)
    readonly property var cue: controller ? controller.cue : ({})
    readonly property var music: gameSub && controller ? controller.music : ({})
    readonly property var police: gameSub && controller ? controller.police : ({})
    readonly property var captionLines: {
        const list = cue.channels && cue.channels.length ? cue.channels : [cue]
        return list.filter(line => (line.source_kind || line.channel) !== "music" &&
            (line.source || line.translation || line.source_text || line.translated_text || line.text))
            .map(line => ({ kind: line.source_kind || line.channel || "", speaker: line.speaker || "",
                 speakerRole: line.speaker_role || line.speaker || "",
                 audioId: line.audio_id || "", presentationId: line.presentation_id || "",
                 updatedAt: line.police_started_us ? line.police_started_us / 1000000 : undefined,
                 original: line.source_text || line.original || (line.source_kind ? line.source : "") || "",
                 translation: line.translated_text || line.translation || line.text || "" }))
            .filter(line => {
                if (!gameSub) return true
                if (line.kind === "police") return showPolice
                if (line.kind === "podcast" || line.kind === "radio") return showRadio
                return showNpc
            })
            .filter(line => format(line.original, line.translation, line.kind) !== "")
    }
    readonly property var broadcastLines: captionLines.filter(line => line.kind === "radio").slice(-1)
    readonly property var podcastLines: captionLines.filter(line => line.kind === "podcast").slice(-1)
    readonly property var dialogueLines: captionLines.filter(line => line.kind !== "radio" && line.kind !== "podcast" && line.kind !== "police").slice(-2)
    readonly property bool hasCentralSpeech: dialogueLines.length > 0 || podcastLines.length > 0
    readonly property var policeLines: captionLines.filter(line => line.kind === "police").slice(0, 2)
    readonly property string songTitle: music.title || ""
    readonly property var lyricPanelLines: {
        if (!songTitle) return []
        const lines = [{ title: songTitle, text: music.artist || "", muted: true }]
        for (const cue of music.cues || []) {
            const text = format(cue.original, cue.translation)
            if (text) lines.push({ text: text, muted: cue.index !== music.current_index })
        }
        return lines
    }
    readonly property var policeFacts: {
        const result = []
        if (!policeLines.length) return result
        const place = police.location || {}
        const vehicle = police.mobility || {}
        const appearance = police.appearance || {}
        if (place.label && translatedFact(place.label)) result.push(place.label)
        if (vehicle.model && translatedFact(vehicle.model)) result.push(vehicle.model)
        if (appearance.description && translatedFact(appearance.description)) result.push(appearance.description)
        return result
    }
    readonly property bool hasContent: captionLines.length > 0 || lyricPanelLines.length > 0 || policeFacts.length > 0
    readonly property var dialoguePanelLines: dialogueLines.map(root.panelLine)
    readonly property var broadcastPanelLines: broadcastLines.map(root.panelLine)
    readonly property var podcastPanelLines: podcastLines.map(root.panelLine)
    readonly property var policePanelLines: (policeFacts.length ? [{ text: policeFacts.join("\n"), muted: true }] : [])
        .concat(policeLines.map(root.panelLine))
    readonly property string overlayKey: JSON.stringify([dialoguePanelLines, broadcastPanelLines, podcastPanelLines,
        policePanelLines, lyricPanelLines,
        grouped ? supplementalLines : []])

    function translatedFact(value) {
        return displayMode === "original" || !/[\u3400-\u9fff]/.test(value)
    }
    function format(original, translation, kind) {
        original = original || ""
        translation = translation || ""
        const radioCode = kind === "police" && /^[A-Z]?\d+(?:[-\s,/:.]+[A-Z]?\d+)*[.,!?]?$/.test(translation.trim())
        if (gameSub && !radioCode && !/[가-힣]/.test(translation)) translation = ""
        if (displayMode === "original") return original
        if (displayMode === "both") return original && translation && original !== translation ? translation + "\n" + original : translation || original
        return translation
    }
    function label(kind, speaker) {
        if (kind === "radio") return qsTr("라디오")
        if (kind === "podcast") return qsTr("팟캐스트")
        if (kind === "npc") return qsTr("주변 인물 대사")
        if (kind === "police") {
            if (speaker === "dispatcher") return qsTr("상황실")
            if (speaker === "officer") return qsTr("현장 경찰")
            if (speaker === "air_dispatch") return qsTr("항공 지원")
            return qsTr("경찰 무전")
        }
        return ""
    }
    function avoidRegions(x, span, y, boxHeight, panels = []) {
        if (width <= 0 || height <= 0) return 0
        const low = Math.min(margin, Math.max(0, height - boxHeight))
        const high = Math.max(low, height - boxHeight - margin)
        const preferred = Math.max(low, Math.min(high, y))
        const gap = 6
        const reserved = panels.filter(panel => panel.lines.length).map(panel => ({
            left: panel.x / width, right: (panel.x + panel.width) / width,
            top: panel.y / height, bottom: (panel.y + panel.height) / height
        }))
        const blocked = protectedRegions.concat(reserved)
            .filter(region => region.left * width < x + span && region.right * width > x)
        const candidates = [preferred, low, high]
        for (const region of blocked) {
            candidates.push(region.top * height - boxHeight - gap)
            candidates.push(region.bottom * height + gap)
        }
        let best = preferred
        let distance = Infinity
        for (const candidate of candidates) {
            const next = Math.abs(candidate - preferred)
            if (candidate >= low && candidate <= high && next < distance && blocked.every(region =>
                candidate + boxHeight + gap <= region.top * height + 0.01 ||
                candidate >= region.bottom * height + gap - 0.01)) {
                distance = next
                best = candidate
            }
        }
        return best
    }
    function preferredY(boxHeight) {
        if (captionPosition === "top") return margin
        if (captionPosition === "middle") return (height - boxHeight) / 2
        return height - boxHeight - margin
    }
    function invalidate() {
        Qt.callLater(root.renderOverlay)
    }
    function renderOverlay() {
        if (!visible || width < 16 || height < 16) {
            framedoubler.clearSubtitleOverlay(gameSub)
            return
        }
        const canvas = Qt.size(Math.round(width), Math.round(height))
        if (channelHud && (hasContent || (showPolice && police.lastReport?.confirmed))
                && typeof framedoubler.renderGameSubChannelHud === "function") {
            const channels = captionLines.map(line => ({
                visible: true, source: line.kind, audioId: line.audioId, presentationId: line.presentationId,
                original: line.original, translation: line.translation, speaker: line.speaker,
                speakerRole: line.speakerRole, updatedAt: line.updatedAt
            }))
            const song = !music.audio_id ? null : ({
                audioId: music.audio_id, title: music.title, artist: music.artist,
                currentIndex: music.current_index, positionSeconds: music.position_seconds,
                instrumental: music.instrumental,
                cues: (music.cues || []).map(cue => ({ index: cue.index, startSeconds: cue.start_seconds,
                    endSeconds: cue.end_seconds, original: cue.original, translation: cue.translation }))
            })
            if (framedoubler.renderGameSubChannelHud(Qt.resolvedUrl("FdGameSubChannelHud.qml"), canvas, {
                    active: true, caption: { visible: channels.length > 0, channels: channels }, music: song,
                    policeStatus: showPolice ? police : null, policeEnabled: showPolice,
                    radioEnabled: showRadio, npcEnabled: showNpc, reducedMotion: Theme.reduced, pixelRatio: 1,
                    displayMode: displayMode === "original" ? 1 : displayMode === "both" ? 2 : 0,
                    size: captionSize, style: captionStyle, backgroundOpacity: backgroundOpacity,
                    position: captionPosition === "top" ? "top" : captionPosition === "middle" ? "middle" : "belowOfficial"
                })) return
        }
        if (!hasContent) {
            framedoubler.clearSubtitleOverlay(gameSub)
            return
        }
        const activePanels = [podcastPanel, dialoguePanel, policePanel, broadcastPanel, lyricPanel, groupedPanel]
            .filter(panel => panel.lines.length)
        for (const panel of activePanels) panel.layoutLines()
        const panels = activePanels.map(panel => ({x: panel.x, y: panel.y, width: panel.width, height: panel.height,
                scale: panel.scale, bodySize: panel.bodySize, centered: panel.centered,
                rightAligned: panel.rightAligned, lines: panel.lines}))
        framedoubler.renderSubtitleOverlay(canvas, panels, Theme.fontUi, captionStyle, backgroundOpacity, gameSub)
    }
    onOverlayKeyChanged: invalidate()
    onHasContentChanged: invalidate()
    onCaptionPositionChanged: invalidate()
    onCaptionLayoutChanged: invalidate()
    onCaptionStyleChanged: invalidate()
    onBackgroundOpacityChanged: invalidate()
    onCaptionSizeChanged: invalidate()
    onDisplayModeChanged: invalidate()
    onProtectedRegionsChanged: invalidate()
    onCueChanged: if (channelHud) invalidate()
    onMusicChanged: if (channelHud) invalidate()
    onPoliceChanged: if (channelHud) invalidate()
    onShowPoliceChanged: invalidate()
    onShowRadioChanged: invalidate()
    onShowNpcChanged: invalidate()
    onWidthChanged: invalidate()
    onHeightChanged: invalidate()
    onVisibleChanged: invalidate()
    Component.onCompleted: invalidate()
    Component.onDestruction: framedoubler.clearSubtitleOverlay(gameSub)

    component CaptionText: Text {
        textFormat: Text.PlainText
    }

    component CaptionPanel: Rectangle {
        id: panel
        required property var lines
        required property int bodySize
        property bool centered: false
        property bool rightAligned: false
        height: content.implicitHeight + 12
        visible: lines.length > 0
        opacity: 0
        color: root.captionStyle === "background" ? Qt.rgba(0, 0, 0, root.backgroundOpacity / 100) : "transparent"
        radius: 7
        function layoutLines() {
            for (let index = 0; index < lineItems.count; ++index)
                lineItems.itemAt(index)?.forceLayout()
            content.forceLayout()
        }
        onHeightChanged: if (lines && lines.length) root.invalidate()

        Column {
            id: content
            x: 11; y: 6
            width: Math.max(1, parent.width - 22)
            spacing: 4
            Repeater {
                id: lineItems
                model: panel.lines
                delegate: Column {
                    required property var modelData
                    width: content.width
                    CaptionText {
                        text: parent.modelData.title || ""
                        visible: text !== ""
                        width: parent.width
                        elide: Text.ElideRight
                        horizontalAlignment: panel.centered ? Text.AlignHCenter : Text.AlignLeft
                        font.family: Theme.fontUi; font.pixelSize: Math.max(10, Math.round(panel.bodySize * 0.76))
                        font.weight: Font.Medium; color: "white"
                    }
                    CaptionText {
                        text: parent.modelData.text
                        visible: text !== ""
                        width: parent.width
                        horizontalAlignment: panel.centered ? Text.AlignHCenter : Text.AlignLeft
                        wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight
                        font.family: Theme.fontUi
                        font.pixelSize: parent.modelData.muted ? Math.max(10, Math.round(panel.bodySize * 0.82)) : panel.bodySize
                        font.weight: parent.modelData.muted ? Font.Medium : Font.DemiBold
                        color: parent.modelData.muted ? "#d6dae4" : "white"
                    }
                }
            }
        }
    }

    function panelLine(line) {
        const speaker = line.kind === "podcast" && line.speaker ? line.speaker : label(line.kind, line.speakerRole)
        const text = format(line.original, line.translation, line.kind)
        return { text: speaker ? "[" + speaker + "] " + text : text }
    }

    CaptionPanel {
        id: dialoguePanel
        objectName: "caption-dialogue"
        width: root.width * 0.62
        x: (root.width - width) / 2
        y: root.avoidRegions(x, width, root.preferredY(height), height, [podcastPanel])
        centered: true
        bodySize: Math.round(root.captionFont)
        lines: root.grouped ? [] : root.dialoguePanelLines
    }

    CaptionPanel {
        id: broadcastPanel
        objectName: "caption-broadcast"
        width: root.width * 0.32
        x: root.margin
        y: root.avoidRegions(x, width, root.height * 0.39, height, [policePanel, podcastPanel, dialoguePanel])
        bodySize: root.sideFont
        lines: root.grouped ? [] : root.broadcastPanelLines
    }

    CaptionPanel {
        id: policePanel
        objectName: "caption-police"
        width: root.width * 0.30
        x: root.margin
        y: root.avoidRegions(x, width, root.margin, height)
        bodySize: root.sideFont
        lines: root.grouped ? [] : root.policePanelLines
    }

    CaptionPanel {
        id: podcastPanel
        objectName: "caption-podcast"
        width: root.width * 0.70
        x: (root.width - width) / 2
        y: root.avoidRegions(x, width, root.height - height - root.margin, height, [policePanel])
        centered: true
        bodySize: Math.round(root.captionFont)
        lines: root.grouped ? [] : root.podcastPanelLines
    }

    CaptionPanel {
        id: lyricPanel
        objectName: "caption-lyrics"
        width: root.width * 0.32
        x: root.width - width - root.margin
        y: root.avoidRegions(x, width, root.height * 0.36, height, [podcastPanel, dialoguePanel])
        rightAligned: true
        bodySize: Math.round(Math.max(11, root.height * 29 / 1080))
        lines: root.grouped ? [] : root.lyricPanelLines
    }

    CaptionPanel {
        id: groupedPanel
        objectName: "caption-grouped"
        width: root.width * 0.72
        scale: Math.min(1, Math.max(1, root.height - 2 * root.margin) / height)
        transformOrigin: Item.TopLeft
        x: (root.width - width * scale) / 2
        y: root.avoidRegions(x, width * scale, root.preferredY(height * scale), height * scale)
        centered: true
        bodySize: Math.round(root.captionFont)
        lines: root.grouped ? root.broadcastPanelLines.concat(root.lyricPanelLines, root.policePanelLines,
            root.podcastPanelLines, root.dialoguePanelLines, root.supplementalLines) : []
    }
}
