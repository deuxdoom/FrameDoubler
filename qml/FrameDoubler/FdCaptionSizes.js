// SPDX-License-Identifier: GPL-3.0-only
.pragma library

var defaultFont = "suite"

// Presets -1 through 3. Keep the 1080p small preset as the HUD reference.
var presets = [
    { px: 20, minimum: 9,  speech: 0.70, preview: 16 },
    { px: 26, minimum: 11, speech: 0.84, preview: 20 },
    { px: 32, minimum: 13, speech: 1.00, preview: 24 },
    { px: 40, minimum: 15, speech: 1.16, preview: 30 },
    { px: 48, minimum: 18, speech: 1.40, preview: 36 }
]

function preset(size) {
    return presets[Math.max(-1, Math.min(3, size)) + 1] || presets[1]
}

function scale(size) {
    return preset(size).px / presets[1].px
}
