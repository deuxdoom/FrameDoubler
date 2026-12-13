import QtQuick
import "FdCaptionSizes.js" as Sizes

VSeg {
    objectName: "caption-font-picker"
    readonly property var families: framedoubler.captionFonts
    readonly property string selected: framedoubler.preferences.captionFont || Sizes.defaultFont
    readonly property string family: families[current] || Theme.fontUi
    options: [
        { id: "malgun", label: qsTr("맑은 고딕"), disabled: !families.malgun },
        { id: "nanum", label: qsTr("나눔스퀘어 네오"), disabled: !families.nanum },
        { id: "pretendard", label: qsTr("프리텐다드") },
        { id: "suite", label: "SUITE", disabled: !families.suite }
    ]
    current: families[selected] ? selected : "pretendard"
    onPicked: id => framedoubler.setPreference("captionFont", id)
}
