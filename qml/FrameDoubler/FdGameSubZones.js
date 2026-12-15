// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var sideMargin = .015
var zoneWidth = .300
var zoneHeight = .200
var rowStep = zoneHeight + .020
var firstRow = .108
var minimap = { x: .017, y: .818, w: .157, h: .156 }

function zone(id, column, top) {
    const step = (1 - 2 * sideMargin - zoneWidth) / 2
    return { id: id, x: sideMargin + column * step, y: top, w: zoneWidth, h: zoneHeight }
}

var zones = [
    zone("upperLeft", 0, firstRow),
    zone("upperCenter", 1, firstRow),
    zone("upperRight", 2, firstRow),
    zone("middleLeft", 0, firstRow + rowStep),
    zone("middleRight", 2, firstRow + rowStep),
    zone("bottomLeft", 0, firstRow + 2 * rowStep),
    zone("bottomCenter", 1, .890 - zoneHeight / 2),
    zone("bottomRight", 2, firstRow + 2 * rowStep)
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

function layout(space) {
    const bottom = find("bottomCenter")
    // Move the whole band first, then lower shorter captions inside it.
    const target = space < 0 ? bottom.y - space : Math.min(bottom.y, 1 - space - bottom.h)
    const top = Math.min(target, 1 - bottomInset - bottom.h)
    return zones.map(zone => zone === bottom ? Object.assign({}, zone, { y: top, offset: target - top }) : zone)
}

var channels = ["police", "radio", "npc", "music"]
var keys = { police: "gameSubPoliceZone", radio: "gameSubRadioZone",
    npc: "gameSubNpcZone", music: "gameSubMusicZone" }
var defaults = { police: "upperLeft", radio: "bottomCenter", npc: "bottomLeft", music: "middleRight" }
var legacyNpc = { top: "upperCenter", bottom: "bottomCenter" }

function find(id, areas = zones) {
    return areas.find(zone => zone.id === id)
}

function preferred(prefs) {
    const result = {}
    for (const channel of channels) {
        const saved = prefs[keys[channel]]
        const migrated = channel === "npc" && !saved ? find(legacyNpc[prefs.gameSubPosition]) : null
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
