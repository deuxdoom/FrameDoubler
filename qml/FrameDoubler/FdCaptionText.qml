// SPDX-License-Identifier: GPL-3.0-only
import QtQuick

Text {
    id: line
    property real extraOutline: style === Text.Outline ? 1 : 0

    // Text.Outline has a fixed width. Extend the dark edge behind the original glyphs.
    Repeater {
        model: line.extraOutline && line.visible && line.text.length ? 4 : 0
        Text {
            required property int index
            z: -1
            x: index === 0 ? -line.extraOutline : index === 1 ? line.extraOutline : 0
            y: index === 2 ? -line.extraOutline : index === 3 ? line.extraOutline : 0
            width: line.width
            text: line.textFormat === Text.StyledText ? line.text.replace(/<\/?font\b[^>]*>/gi, "") : line.text
            textFormat: line.textFormat
            font: line.font
            color: line.styleColor
            style: Text.Outline
            styleColor: line.styleColor
            horizontalAlignment: line.horizontalAlignment
            wrapMode: line.wrapMode
            elide: line.elide
            maximumLineCount: line.maximumLineCount
            renderTypeQuality: line.renderTypeQuality
        }
    }
}
