// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var zones = [
    { id: "upperLeft", x: .034, y: .128, w: .280, h: .282 },
    { id: "upperCenter", x: .330, y: .164, w: .340, h: .200 },
    { id: "upperRight", x: .686, y: .128, w: .280, h: .224 },
    { id: "middleLeft", x: .034, y: .460, w: .280, h: .272 },
    { id: "middleCenter", x: .330, y: .548, w: .340, h: .196 },
    { id: "middleRight", x: .686, y: .390, w: .280, h: .342 },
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

var sideMargin = .015

function alignment(id) {
    return id?.endsWith("Left") ? "left" : id?.endsWith("Right") ? "right" : "center"
}

function channelZone(zone, channel, areas = zones) {
    if (!zone || (channel !== "music" && channel !== "npc" && channel !== "radio")) return zone
    const side = alignment(zone.id)
    if (side === "center") return zone
    const x = side === "left" ? sideMargin : 1 - sideMargin - zone.w
    if (channel !== "music") return Object.assign({}, zone, { x: x })
    // Use the shared vertical space on both sides, clear of the taller police card.
    const opposite = find(zone.id.replace(/(Left|Right)$/, side === "left" ? "Right" : "Left"), areas)
    const y = Math.max(zone.y, opposite.y)
    const h = Math.min(zone.y + zone.h, opposite.y + opposite.h) - y
    return Object.assign({}, zone, { x: x, y: y, h: h })
}

function rect(id, video, areas = zones, channel) {
    const zone = channelZone(find(id, areas), channel, areas)
    return zone ? Qt.rect(video.x + zone.x * video.width, video.y + zone.y * video.height,
        zone.w * video.width, zone.h * video.height) : Qt.rect(0, 0, 0, 0)
}

function bottomOffset(id, areas) {
    return id === "bottomCenter" ? find(id, areas).offset : 0
}

function distance(a, b) {
    const x = a.x + a.w / 2 - b.x - b.w / 2
    const y = a.y + a.h / 2 - b.y - b.h / 2
    return x * x + y * y
}

function allocate(choices, active, protectedRegions, areas = zones) {
    const result = {}
    const available = areas.slice()
    function fits(area, channel) {
        const zone = channelZone(area, channel, areas)
        return !protectedRegions.some(region => zone.x < region.right && zone.x + zone.w > region.left
            && zone.y < region.bottom && zone.y + zone.h > region.top)
    }
    for (const channel of channels) {
        if (!active[channel]) continue
        const index = available.findIndex(zone => zone.id === choices[channel] && fits(zone, channel))
        if (index >= 0) result[channel] = available.splice(index, 1)[0].id
    }
    for (const channel of channels) {
        if (!active[channel] || result[channel]) continue
        const target = find(choices[channel], areas) ?? find(defaults[channel], areas)
        available.sort((a, b) => distance(a, target) - distance(b, target))
        const index = available.findIndex(zone => fits(zone, channel))
        if (index >= 0) result[channel] = available.splice(index, 1)[0].id
    }
    return result
}
