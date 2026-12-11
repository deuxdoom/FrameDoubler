import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as Basic

VGroup {
    id: group
    required property Item dialogParent
    readonly property var assets: framedoubler.gameSubAssets
    readonly property bool busy: assets.checking || assets.activePackage !== ""
    readonly property bool inUse: framedoubler.gameSub.enabled
    readonly property bool useDrive: framedoubler.preferences.gameSubSource === "drive"

    function name(id) {
        switch (id) {
        case "worker": return qsTr("게임 자막 공통 런타임")
        case "radio": return qsTr("라디오와 팟캐스트")
        case "music": return qsTr("노래 가사")
        case "npc": return qsTr("주변 인물 대사")
        case "police": return qsTr("경찰 무전")
        }
        return id
    }

    VRow {
        label: qsTr("내려받기 경로")
        VSeg {
            objectName: "set-gamesub-source"
            enabled: !group.busy
            options: [{ id: "github", label: "GitHub" }, { id: "drive", label: "Google Drive" }]
            current: group.useDrive ? "drive" : "github"
            onPicked: id => framedoubler.setPreference("gameSubSource", id)
        }
    }

    VRow {
        visible: !group.useDrive || group.assets.status !== "" || group.busy
        label: group.useDrive ? qsTr("설치") : qsTr("다운로드")
        hint: group.assets.status || (group.useDrive ? "" : qsTr("필요한 자료를 골라 설치하세요. 공통 런타임은 한 번만 설치하면 됩니다."))
        hintBelow: true
        VButton {
            objectName: "gamesub-check"
            visible: !group.useDrive && !group.busy
            enabled: !group.inUse
            primary: true
            text: qsTr("다운로드 목록 확인")
            onClicked: group.assets.check()
        }
        VButton {
            objectName: "gamesub-cancel"
            visible: group.busy
            text: qsTr("取消")
            onClicked: group.assets.cancel()
        }
    }

    Basic.ProgressBar {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.bottomMargin: 6
        visible: group.busy
        indeterminate: group.assets.checking
        value: group.assets.progress
        palette.highlight: Theme.accent
        Accessible.name: qsTr("다운로드 진행률")
    }

    VRow {
        visible: group.useDrive
        label: qsTr("로컬 ZIP 설치")
        hint: qsTr("받은 ZIP과 분할 파일을 %1 폴더에 그대로 복사하면 자동으로 설치합니다.")
                 .arg("runtime_local\\gamesub")
        hintBelow: true
        VButton {
            objectName: "gamesub-drive-open"
            primary: true
            text: qsTr("다운로드")
            onClicked: Qt.openUrlExternally(group.assets.mirrorUrl)
        }
        VButton {
            text: qsTr("폴더 열기")
            onClicked: group.assets.openDirectory()
        }
        VButton {
            text: qsTr("로컬 ZIP 다시 확인")
            enabled: !group.busy && !group.inUse
            onClicked: group.assets.importLocal()
        }
    }

    Repeater {
        model: group.assets.packages
        delegate: VRow {
            id: row
            required property var modelData
            objectName: "gamesub-package-" + modelData.id
            label: group.name(modelData.id)
            hint: modelData.available
                  ? (group.useDrive ? qsTr("설치 %1").arg(modelData.installedSize)
                                    : qsTr("다운로드 %1 · 설치 %2").arg(modelData.downloadSize).arg(modelData.installedSize))
                  : ""
            hintBelow: true
            Row {
                spacing: 6
                VTag {
                    anchors.verticalCenter: parent.verticalCenter
                    text: group.assets.activePackage === row.modelData.id ? qsTr("설치 중 %1%").arg(Math.round(group.assets.progress * 100))
                        : row.modelData.installed ? qsTr("已安装")
                        : row.modelData.present ? qsTr("복구 필요") : qsTr("설치되지 않음")
                    kind: row.modelData.installed ? "ok" : row.modelData.present ? "warn" : ""
                }
                VButton {
                    visible: !group.useDrive && row.modelData.available
                    enabled: !group.busy && !group.inUse
                    text: row.modelData.present ? qsTr("修复") : qsTr("설치")
                    onClicked: group.assets.download(row.modelData.id)
                }
                VButton {
                    visible: row.modelData.present
                    enabled: !group.busy && !group.inUse
                    text: qsTr("删除")
                    ghost: true
                    onClicked: {
                        removeConfirm.packageId = row.modelData.id
                        removeConfirm.open()
                    }
                }
            }
        }
    }

    VConfirm {
        id: removeConfirm
        parent: group.dialogParent
        property string packageId: ""
        title: qsTr("删除")
        text: qsTr("‘%1’ 자료를 삭제할까요?").arg(group.name(packageId))
        glyph: "trash"
        acceptText: qsTr("删除")
        acceptEnabled: !group.busy && !group.inUse
        focusCancel: true
        onAccepted: group.assets.remove(packageId)
    }
}
