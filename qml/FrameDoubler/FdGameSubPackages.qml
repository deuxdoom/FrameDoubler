import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as Basic

VGroup {
    id: group
    required property Item dialogParent
    readonly property var assets: framedoubler.gameSubAssets
    readonly property bool busy: assets.busy
    readonly property bool inUse: framedoubler.gameSub.enabled
    readonly property bool translationBusy: assets.translationBusy
    readonly property bool migrating: assets.migrationBusy
    readonly property bool updateAvailable: !!assets.availableVersion
    readonly property bool useDrive: framedoubler.preferences.gameSubSource === "drive"

    VRow {
        label: qsTr("내려받기 경로")
        helpTopic: "sub-source"
        VSeg {
            objectName: "set-gamesub-source"
            enabled: !group.busy
            options: [{ id: "github", label: "GitHub" }, { id: "drive", label: "Google Drive" }]
            current: group.useDrive ? "drive" : "github"
            onPicked: id => framedoubler.setPreference("gameSubSource", id)
        }
    }

    VRow {
        visible: group.useDrive && !group.assets.ready
        label: "Google Drive"
        helpTopic: "sub-drive"
        hint: qsTr("ZIP과 분할 파일을 %1 폴더에 모두 복사한 뒤 확인 창에서 설치를 선택하세요.")
                 .arg("runtime_local\\gamesub")
        hintBelow: true
        Row {
            spacing: 6
            VButton {
                objectName: "gamesub-drive-open"
                primary: true
                text: qsTr("다운로드")
                onClicked: Qt.openUrlExternally(group.assets.mirrorUrl)
            }
            VButton {
                objectName: "gamesub-open-directory"
                text: qsTr("폴더 열기")
                onClicked: group.assets.openDirectory()
            }
        }
    }

    VRow {
        objectName: "gamesub-base-install"
        label: qsTr("GTA 6 자막 자료")
        helpTopic: "sub-install"
        hint: group.assets.status || (group.assets.checking ? qsTr("다운로드 목록 확인")
            : group.assets.ready ? qsTr("已安装") : qsTr("공통 런타임과 자막 4종을 한 번에 설치합니다."))
        hintBelow: true
        Row {
            spacing: 6
            VButton {
                objectName: group.busy ? "gamesub-cancel" : group.useDrive ? "gamesub-local-check" : "gamesub-install"
                visible: !group.assets.ready && !group.translationBusy
                enabled: !group.inUse
                primary: !group.busy && !group.useDrive
                text: group.busy ? qsTr("取消") : group.useDrive ? qsTr("로컬 ZIP 다시 확인") : qsTr("다운로드 및 설치")
                onClicked: {
                    if (group.busy) group.assets.cancel()
                    else if (group.useDrive) group.assets.importLocal()
                    else group.assets.download()
                }
            }
            VButton {
                visible: !group.busy && group.assets.hasFiles
                enabled: !group.inUse
                text: qsTr("删除")
                ghost: true
                onClicked: removeConfirm.open()
            }
        }
    }

    VRow {
        objectName: "gamesub-base-update"
        visible: group.assets.hasTranslations
        label: "FrameDoubler · " + qsTr("번역 버전")
        helpTopic: "sub-source"
        hintBelow: true
        hintColor: group.updateAvailable ? Theme.accent : Theme.t2
        readonly property string currentVersion: group.assets.translationVersion || qsTr("버전 정보 없음")
        hint: group.updateAvailable ? currentVersion + " → " + group.assets.availableVersion
                + " · " + (group.assets.updateBytes / 1000000).toFixed(1) + " MB"
            : group.useDrive ? currentVersion + " · " + qsTr("번역 업데이트는 GitHub에서 확인할 수 있습니다.")
            : currentVersion
        VButton {
            objectName: group.translationBusy ? "gamesub-translation-cancel"
                : group.updateAvailable ? "gamesub-translation-update" : "gamesub-translation-check"
            enabled: !group.busy || group.translationBusy
            primary: (group.updateAvailable || !group.assets.hasOriginals) && !group.busy
            text: group.translationBusy ? qsTr("取消")
                : group.updateAvailable ? qsTr("번역 업데이트")
                : !group.assets.hasOriginals ? qsTr("기본 자막 업데이트") : qsTr("업데이트 확인")
            onClicked: {
                if (group.translationBusy) group.assets.cancel()
                else if (group.updateAvailable) group.assets.updateTranslations()
                else group.assets.checkTranslations()
            }
        }
    }

    VRow {
        label: qsTr("송그릴 자막 마이그레이션")
            + (group.assets.songGryllsVersion ? " · " + group.assets.songGryllsVersion : "")
        helpTopic: "sub-migration"
        hintBelow: true
        hintColor: group.assets.migrationStatus || group.assets.songGryllsActive ? Theme.accent : Theme.t2
        hint: !group.assets.ready ? qsTr("먼저 GTA 6 자막 자료를 설치하세요.")
            : group.migrating ? group.assets.migrationStatus
            : (group.assets.songGryllsActive
                ? qsTr("송그릴 %1 적용 중 · 가사는 기본 번역을 사용합니다.").arg(group.assets.songGryllsVersion)
                : qsTr("기본 번역 사용 중 · 경찰 무전, 주변 인물, 라디오와 팟캐스트를 전환합니다.")) + (group.assets.migrationStatus ? "\n" + group.assets.migrationStatus : "")
        Row {
            spacing: 6
            VButton {
                objectName: "gamesub-migration-manual"
                visible: !group.migrating
                enabled: group.assets.ready
                text: qsTr("수동 업데이트")
                onClicked: group.assets.openSongGryllsFolder()
            }
            VButton {
                objectName: "gamesub-migration-update"
                visible: group.assets.ready && group.assets.songGryllsInstalled && !group.migrating
                enabled: !group.busy
                text: qsTr("업데이트 확인 및 적용")
                onClicked: group.assets.checkSongGrylls()
            }
            VButton {
                objectName: "gamesub-migration-apply"
                enabled: group.assets.ready && (!group.busy || group.migrating)
                primary: !group.assets.songGryllsActive && !group.busy
                text: group.migrating ? qsTr("取消")
                    : group.assets.songGryllsActive ? qsTr("기본 번역으로 복원")
                    : group.assets.songGryllsInstalled ? qsTr("송그릴 번역 사용") : qsTr("다운로드 및 적용")
                onClicked: {
                    if (group.migrating) group.assets.cancel()
                    else if (group.assets.songGryllsActive) group.assets.restoreTranslations()
                    else group.assets.useSongGrylls()
                }
            }
        }
    }
    Text {
        objectName: "gamesub-migration-credit"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.topMargin: 3
        textFormat: Text.StyledText
        text: qsTr("제작") + ' <a href="author">' + qsTr("송그릴 (SongGrylls)") + '</a>  ·  '
            + qsTr("출처") + ' <a href="source">GitHub</a>'
        color: Theme.t2
        linkColor: Theme.accent
        font.family: Theme.fontUi
        font.pixelSize: 12
        wrapMode: Text.Wrap
        onLinkActivated: link => Qt.openUrlExternally(link === "author" ? group.assets.songGryllsAuthor : group.assets.songGryllsSource)
        HoverHandler { cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor }
    }

    Basic.ProgressBar {
        Layout.fillWidth: true
        Layout.topMargin: 4
        Layout.bottomMargin: 6
        visible: group.migrating || group.translationBusy || (group.busy && !group.assets.ready)
        indeterminate: group.assets.checking || (group.migrating && group.assets.progress < 0)
        value: Math.max(0, group.assets.progress)
        palette.highlight: Theme.accent
        Accessible.name: qsTr("다운로드 진행률")
    }

    VConfirm {
        id: removeConfirm
        parent: group.dialogParent
        title: qsTr("删除")
        text: qsTr("설치된 GTA 6 자막 자료를 모두 삭제할까요?")
        glyph: "trash"
        acceptText: qsTr("删除")
        acceptEnabled: !group.busy && !group.inUse
        focusCancel: true
        onAccepted: group.assets.remove()
    }
}
