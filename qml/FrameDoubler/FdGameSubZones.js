// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var sideMargin = .015
var sideWidth = .280
var zones = [
    { id: "upperLeft", x: sideMargin, y: .128, w: sideWidth, h: .272 },
    { id: "upperCenter", x: .330, y: .164, w: .340, h: .200 },
    { id: "upperRight", x: 1 - sideMargin - sideWidth, y: .128, w: sideWidth, h: .272 },
    { id: "middleLeft", x: sideMargin, y: .460, w: sideWidth, h: .272 },
    { id: "middleCenter", x: .330, y: .548, w: .340, h: .196 },
    { id: "middleRight", x: 1 - sideMargin - sideWidth, y: .460, w: sideWidth, h: .272 },
    { id: "bottomCenter", x: .250, y: .814, w: .500, h: .152 }
]

var minBottomSpace = -8
var defaultBottomSpace = 15
var maxBottomSpace = 25
var bottomInset = .005

function bottomPercent(prefs) {
    return Math.max(minBottomSpace, Math.min(maxBottomSpace, prefs.captionBottomSpace ?? defaultBottomSpace))
}

function bottomSpace(prefs) {
    return bottomPercent(prefs) / 100
}

// Keep the lower band clear without placing the middle row over its neighbours.
function layout(space) {
    const bottom = find("bottomCenter")
    // Move the whole band first, then lower shorter captions inside it.
    const target = space < 0 ? bottom.y - space : Math.min(bottom.y, 1 - space - bottom.h)
    const top = Math.min(target, 1 - bottomInset - bottom.h)
    return zones.map(zone => {
        if (zone === bottom) return Object.assign({}, zone, { y: top, offset: target - top })
        if (!zone.id.startsWith("middle") || zone.y + zone.h <= top - .016) return zone
        const upper = find(zone.id.replace("middle", "upper"))
        const y = Math.max(upper.y + upper.h + .016, top - .016 - zone.h)
        return Object.assign({}, zone, { y: y, h: top - .016 - y })
    })
}

var channels = ["police", "radio", "npc", "music"]
var keys = { police: "gameSubPoliceZone", radio: "gameSubRadioZone",
    npc: "gameSubNpcZone", music: "gameSubMusicZone" }
var defaults = { police: "upperLeft", radio: "bottomCenter", npc: "middleLeft", music: "middleRight" }
var legacyNpc = { top: "upperCenter", middle: "middleCenter", bottom: "bottomCenter" }

function find(id, areas = zones) {
    return areas.find(zone => zone.id === id)
}

function preferred(prefs) {
    const result = {}
    for (const channel of channels) {
        const saved = prefs[keys[channel]]
        const migrated = channel === "npc" ? find(legacyNpc[prefs.gameSubPosition]) : null
        result[channel] = find(saved) ? saved : migrated?.id ?? defaults[channel]
    }
    return result
}

// Radio and podcasts can describe the same utterance in a single snapshot.
function uniqueCaptions(lines) {
    if (lines.length < 2) return lines
    const seen = new Set()
    return lines.filter(line => {
        const source = line.kind || line.source
        const key = JSON.stringify([source === "podcast" ? "radio" : source, line.audioId, line.presentationId,
            line.speaker, line.speakerRole, String(line.original || "").trim(), String(line.translation || "").trim()])
        if (seen.has(key)) return false
        seen.add(key)
        return true
    })
}

function alignment(id) {
    return id?.endsWith("Left") ? "left" : id?.endsWith("Right") ? "right" : "center"
}

function rect(id, video, areas = zones) {
    const zone = find(id, areas)
    return zone ? Qt.rect(video.x + zone.x * video.width, video.y + zone.y * video.height,
        zone.w * video.width, zone.h * video.height) : Qt.rect(0, 0, 0, 0)
}

function bottomOffset(id, areas) {
    return id === "bottomCenter" ? find(id, areas).offset : 0
}

function distance(a, b) {
    const x = (a.x + a.w / 2 - b.x - b.w / 2) * 16 / 9
    const y = a.y + a.h / 2 - b.y - b.h / 2
    return x * x + y * y
}

function unblocked(zone, protectedRegions) {
    return !protectedRegions.some(region => zone.x < region.right && zone.x + zone.w > region.left
        && zone.y < region.bottom && zone.y + zone.h > region.top)
}

function allocate(choices, active, protectedRegions, areas = zones) {
    const result = {}
    const available = areas.filter(zone => unblocked(zone, protectedRegions))
    for (const channel of channels) {
        if (!active[channel]) continue
        const index = available.findIndex(zone => zone.id === choices[channel])
        if (index >= 0) result[channel] = available.splice(index, 1)[0].id
    }
    for (const channel of channels) {
        if (!active[channel] || result[channel] || !available.length) continue
        const target = find(choices[channel], areas) ?? find(defaults[channel], areas)
        let best = 0
        for (let i = 1; i < available.length; ++i)
            if (distance(available[i], target) < distance(available[best], target)) best = i
        result[channel] = available.splice(best, 1)[0].id
    }
    return result
}
