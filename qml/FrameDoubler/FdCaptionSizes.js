// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var defaultFont = "suite"
var dispatchPx = 16
var defaultSize = 1
var inheritSize = -1

// Keep Small (0) as the 1080p reference for the channel ratios.
var presets = [
    { px: 26, minimum: 11, speech: 0.84, preview: 20 },
    { px: 32, minimum: 13, speech: 1.00, preview: 24 },
    { px: 40, minimum: 15, speech: 1.16, preview: 30 },
    { px: 48, minimum: 18, speech: 1.40, preview: 36 }
]

function preset(size) {
    return presets[Math.max(0, Math.min(3, size))] || presets[defaultSize]
}

function scale(size) {
    return preset(size).px / preset(0).px
}

function lyricPx(size) {
    return Math.round((dispatchPx + preset(0).px) * .5 * scale(size))
}

function selected(value, fallback = inheritSize) {
    return Number.isInteger(value) && value >= 0 && value < presets.length ? value : fallback
}
