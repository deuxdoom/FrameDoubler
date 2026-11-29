import QtQuick
import QtQuick.Controls

// The star beside a card or row name in the pro panel: empty until clicked, then yellow.
Item {
    id: star
    property string key: ""
    readonly property bool starred: FdFavorites.has(key)
    objectName: "favorite-star-" + key
    implicitWidth: 18
    implicitHeight: 18
    VIcon {
        anchors.centerIn: parent
        name: star.starred ? "starfilled" : "star"
        size: 14
        color: star.starred ? FdFavorites.starColor : hover.hovered ? Theme.t1 : Theme.t3
        opacity: star.starred || hover.hovered ? 1 : 0.6
    }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { gesturePolicy: TapHandler.WithinBounds; onTapped: FdFavorites.toggle(star.key) }
    ToolTip.visible: hover.hovered
    ToolTip.delay: 500
    ToolTip.text: star.starred ? qsTr("移出收藏") : qsTr("加入收藏")
}
