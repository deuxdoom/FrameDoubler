#pragma once
// Private bridge state shared by cohesive implementation modules.
// Public QML API, ownership, polling and settings contracts remain in QmlPlayerBridge.h.
#include "framedoubler/media/FFmpegDeinterlacer.h"
#include "framedoubler/ui/QmlPlayerBridge.h"
#include "framedoubler/engine/FdClipMarkers.h"
#include "framedoubler/engine/MicrophoneCapture.h"
#include "framedoubler/source/FdCaptureAudioSuggest.h"
#include "framedoubler/gfx/PresentSink.h"
#include "framedoubler/gfx/NvidiaVrr.h"
#include "framedoubler/media/NetworkInput.h"
#include "framedoubler/media/FormatBadgeWindow.h"
#include "framedoubler/ngx/DlssgLite.h"
#include "framedoubler/RuntimePaths.h"
#include <QAbstractNativeEventFilter>
#include <QGuiApplication>
#include <QScreen>
#include <shellapi.h>
#include <QElapsedTimer>
#include <QScopedValueRollback>
#include "framedoubler/ui/EffectAvailability.h"
#include "framedoubler/engine/FrameGenerationSelection.h"
#include "framedoubler/ui/QmlExportQueueModel.h"
#include "framedoubler/ui/FilePreview.h"
#include "framedoubler/ui/UpdateChecker.h"
#include "framedoubler/ui/UiLanguage.h"
#include "framedoubler/ui/AutoWindowsHdr.h"
#include <QQmlEngine>
#include <QMetaMethod>
#include <QMetaProperty>
#include <QSet>

#include <QRegion>
#include <QCursor>
#include <QScreen>
#include <QWindow>

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QDesktopServices>
#include <QStandardPaths>
#include <QKeyEvent>
#include <QKeySequence>
#include <QCoreApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QFile>
#include <QSaveFile>
#include <QTimer>
#include <QThreadPool>
#include <QBuffer>
#include <QImage>

#include <algorithm>
#include <cmath>
#include <chrono>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "framedoubler/Log.h"
#include "framedoubler/RuntimePaths.h"
#include "framedoubler/pipeline/VfgBackend.h"
#include "framedoubler/gfx/GpuSchedulingPriority.h"
#include "framedoubler/engine/ColorLookStore.h"
#include "framedoubler/engine/ColorLut.h"
#include "framedoubler/engine/PlaybackRate.h"
#include "framedoubler/sink/WasapiAudioSink.h"
#include "framedoubler/source/CaptureFormatSelection.h"
#include "framedoubler/source/CaptureCapabilityRange.h"
#include "framedoubler/source/CaptureFormatRank.h"
#include "framedoubler/source/CaptureColorOverride.h"
#include "framedoubler/source/CaptureFrameRate.h"
#include "framedoubler/source/MagewellCapture.h"
#include "framedoubler/source/AverMediaDolby.h"
#include "CapturePreferenceStore.h"
#include <future>
#include <functional>
#include <map>
#include <deque>
// GDI+ is only started here (the overlay draws with it); its headers expect
// min/max, which NOMINMAX builds do not define as macros.
#include <objidl.h>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#pragma comment(lib, "gdiplus.lib")
// 1.4.4's live status rules (正常 / 补帧调度降档 / 输出未达标 / 输入帧率不足).
#include "LiveStatusHistory.h"
// GPU utilization for the performance orb: the Windows "GPU Engine" counters,
// the same source Task Manager reads.
#include <pdh.h>
#include <pdhmsg.h>
#pragma comment(lib, "pdh.lib")
#include <atomic>
#include <set>
#include <mutex>
#include <thread>
#include "framedoubler/pipeline/ColorGradeTables.h"
#include "framedoubler/ui/PlaybackPowerGuard.h"
#include "framedoubler/gfx/D3D12DeviceContext.h"
#include "framedoubler/gfx/PresentationHooks.h"
#include <dxgi1_6.h>
#include <wrl/client.h>
#include "framedoubler/ngx/NrArchitecturePolicy.h"
#include "framedoubler/ngx/FgCompatibilitySession.h"
#include "framedoubler/source/CaptureCardSource.h"
#include "framedoubler/source/DeckLinkCapture.h"
#include "framedoubler/source/CaptureSignalProbe.h"

namespace framedoubler::ui {
class VirtualCaptureAudioSetup;
namespace bridge_detail {
inline QString utf8Of(std::string_view s) { return QString::fromUtf8(s.data(), int(s.size())); }
inline QString utf8Of(const std::wstring& w) { return QString::fromWCharArray(w.c_str(), int(w.size())); }

// Where crash and device-loss hints go: next to the log, where the crash handler in
// apps/framedoubler-qml/main.cpp writes them too.
inline QString lastFailurePath() {
    return QFileInfo(qApp->property("frameDoublerLogFile").toString()).absolutePath() + QStringLiteral("/FrameDoubler-last-failure.txt");
}

// What the user can switch off, for the injected components named in `modules`
// (RTSSHooks64.dll, see gfx::riskyInjections). Empty when none is known.
inline QString injectionAdvice(const QString& modules) {
    QStringList parts;
    if (modules.contains(QStringLiteral("RTSSHooks64.dll"), Qt::CaseInsensitive) && !qApp->property("frameDoublerSoftwareUi").toBool())
        parts << QCoreApplication::translate("QmlPlayerBridge", "检测到 RivaTuner（小飞机 OSD）注入了 FrameDoubler。请把 设置 → 监控软件兼容 设为“自动”并在小飞机运行时重启 FrameDoubler：界面改用兼容绘制，OSD 只显示在视频上");
    return parts.join(QStringLiteral("；"));
}
// Messages and fixed table labels shown to the user, in the interface language
// (UiLanguage.h). Data that only passes through the UI - paths, device, preset and
// LUT names - keeps utf8Of(), and so do log lines.
inline QString uiText(const std::wstring& w) { return framedoubler::ui::i18n::text(w); }
inline QString uiText(std::string_view s) { return framedoubler::ui::i18n::text(QString::fromUtf8(s.data(), int(s.size()))); }
inline std::wstring wideOf(const QString& s) {
    return std::wstring(reinterpret_cast<const wchar_t*>(s.utf16()), size_t(s.size()));
}
inline QString mmss(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    const int total = int(seconds);
    const int h = total / 3600, m = (total % 3600) / 60, s = total % 60;
    return h > 0 ? QStringLiteral("%1:%2:%3").arg(h).arg(m, 2, 10, QLatin1Char('0')).arg(s, 2, 10, QLatin1Char('0'))
                 : QStringLiteral("%1:%2").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}
inline void exportCompletionNotice(bool enabled,uint64_t event,const char* kind){
    const BOOL queued=enabled?MessageBeep(MB_OK):FALSE;
    framedoubler::log::info("export-notify",std::format("kind={} event={} soundEnabled={} systemSoundQueued={}",kind,event,enabled,queued!=FALSE));
}
} // namespace bridge_detail
using namespace bridge_detail;

QVariantMap currentEffectCapabilities(bool refresh=false);
QString unavailableEffects(const engine::EnhancementSettings& settings);
QString disableUnavailableEffects(engine::ChainConfiguration& configuration);
engine::OpticalFlowBackend restoredOpticalFlow(engine::OpticalFlowBackend saved);
ui::EffectGpu effectGpu();

namespace bridge_detail {
// WM_DISPLAYCHANGE reaches every top-level window when a display mode, refresh
// rate or HDR state, or the set of screens, changes: the 可变刷新 state is then
// read once more (DisplayStateService) instead of on a timer.
// A drag-resize or DPI change marks the top-level window; VideoPresenter then
// stretches its buffers instead of reallocating them for every step.
struct DisplayEventFilter final : QAbstractNativeEventFilter {
    bool* changed = nullptr;
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr*) override {
        if (type != "windows_generic_MSG") return false;
        const auto* msg = static_cast<const MSG*>(message);
        switch (msg->message) {
        case WM_DISPLAYCHANGE: if (changed) *changed = true; break;
        case WM_ENTERSIZEMOVE: SetPropW(msg->hwnd, L"FrameDoubler.InteractiveMove", HANDLE(1)); break;
        case WM_EXITSIZEMOVE:
            // The video host follows the layout a moment later; resize once, at its final size.
            RemovePropW(msg->hwnd, L"FrameDoubler.InteractiveMove");
            SetPropW(msg->hwnd, L"FrameDoubler.ResizeDeferUntil", HANDLE(uintptr_t(GetTickCount64() + 100)));
            break;
        case WM_DPICHANGED:
            SetPropW(msg->hwnd, L"FrameDoubler.ResizeDeferUntil", HANDLE(uintptr_t(GetTickCount64() + 150)));
            break;
        case WM_DESTROY:
            RemovePropW(msg->hwnd, L"FrameDoubler.InteractiveMove");
            RemovePropW(msg->hwnd, L"FrameDoubler.ResizeDeferUntil");
            break;
        default: break;
        }
        return false;
    }
};
} // namespace bridge_detail

class ModelAssets;

struct QmlPlayerBridge::Impl {
    // Per-layer on/off before the NR master switch turned them all off.
    std::vector<bool> nrMasterRestore;
    std::vector<bool> beautyMasterRestore;   // the same for the beauty group switch
    QQmlEngine* qmlEngine = nullptr;
    engine::EngineController& engine;
    PlayerUiFacade facade;

    // Announce the effective format on the first picture and on format changes.
    std::unique_ptr<media::FormatBadgeWindow> formatBadge;
    std::wstring formatBadgeLabel;
    uint64_t formatBadgeSession = 0, formatBadgeSerial = 0;

    // Last published snapshot and the revision it came from. Polling compares
    // revisions, so an unchanged snapshot costs one comparison per tick.
    engine::PlayerSnapshot snapshot;
    uint64_t publishedRevision = 0;
    bool haveSnapshot = false;
    bool openingSource = false;
    uint64_t openingSessionId = 0;
    uint64_t vramNoticeSession = 0;   // the session the video-memory warning was shown for
    uint64_t tearingNoticeSession = 0;
    QString fgNotice;  // why the engine lowered or stopped VFG, shown once

    // The chain the UI edits, kept in step with the facade's pending settings.
    engine::EffectChain chain;
    engine::EffectChain acceptedChain;
    engine::NodeGraphLayout layout;
    engine::ChainGlobalSettings draftGlobals;
    const engine::EffectChain& activeRuntime() const {
        return chain.mode == engine::ChainMode::Node ? acceptedChain : chain;
    }
    void initializeDefaultNodePositions() {
        if (chain.mode != engine::ChainMode::Node) return;
        for (uint32_t i = 0; i < chain.nodeCount; ++i)
            if (chain.nodes[i].viewX == 0 && chain.nodes[i].viewY == 0) {
                chain.nodes[i].viewX = float(i % 4) * 260;
                chain.nodes[i].viewY = float(i / 4) * 300;
            }
    }
    void restoreConfiguration(const engine::ChainConfiguration& c) {
        draftGlobals = c.editor && c.editor->globals ? *c.editor->globals :
            static_cast<const engine::ChainGlobalSettings&>(c);
        acceptedChain = c.chain;
        chain = c.editor ? c.editor->nodes : c.chain;
        if (c.editor) layout = c.editor->layout;
        else if (chain.mode == engine::ChainMode::Node) layout.initialize(chain);
        selectedNr = c.selectedNr; selectedColour = c.selectedColour;
        // Resolve the old QML-only layout fallback once so duplication, wires
        // and saved coordinates use the same physical rectangles.
        if (!c.editor) initializeDefaultNodePositions();
    }
    engine::ChainValidation validation;
    engine::ChainSession session;
    engine::ChainSession savedSession;
    bool srDefaultPending = false;
    QTimer* sessionSaveTimer = nullptr;
    // 音量 is a shell preference (2026-11-08); a drag is written once it settles.
    QTimer* volumeSaveTimer = nullptr;
    int selectedNr=-1;
    int nrIndex() const {
        if(selectedNr>=0&&uint32_t(selectedNr)<chain.nodeCount&&
           chain.nodes[selectedNr].type==engine::EffectType::NrEnhance)return selectedNr;
        for(uint32_t i=0;i<chain.nodeCount;++i)if(chain.nodes[i].type==engine::EffectType::NrEnhance)return int(i);
        return -1;
    }
    engine::ChainNode* nrNode(){const int i=nrIndex();return i>=0?&chain.nodes[i]:nullptr;}
    int selectedColour=-1;
    int colourIndex() const {
        if(selectedColour>=0&&uint32_t(selectedColour)<chain.nodeCount&&
           chain.nodes[selectedColour].type==engine::EffectType::Color)return selectedColour;
        for(uint32_t i=0;i<chain.nodeCount;++i)if(chain.nodes[i].type==engine::EffectType::Color)return int(i);
        return -1;
    }

    // The window the engine presents into, and the last file the UI opened.
    HWND videoWindow = nullptr;
    // Settings -> Playback "Turn on Windows HDR in fullscreen" and the monitor it turned on.
    AutoWindowsHdr autoHdr;
    HMONITOR autoHdrMonitor = nullptr;
    std::wstring sourceLabel;
    int thumbnailGeneration = 0;
    // The live source kind and label ("" for a file), for the page headers.
    QString liveKind, liveLabel;
    // A live open waiting for the destination page to settle; the
    // generation lets a newer open or a stop cancel it.
    int liveOpenGen = 0;
    QString pendingLiveText;
    // 调色 history: each commit pushes the layer's previous state; a slider
    // drag (edits under 600 ms apart on one layer) is one step.
    struct ColourStep { int index = -1; engine::ColorSettings colour{}; };
    std::vector<ColourStep> colourUndo, colourRedo;
    std::optional<engine::ColorSettings> colourClip;
    qint64 colourLastPushMs = 0;
    int colourLastIndex = -1;
    bool colourReplaying = false;
    // Poster data URL cache, per session.
    uint64_t posterSession = 0;
    QString posterUrl;

    // Keeps the display and system awake while a video plays (AppShell rule: running,
    // not failed, not a still image, transport Playing). Acquired and released on
    // this GUI thread, as SetThreadExecutionState requires.
    PlaybackPowerGuard power;
    std::function<void()> preOpen;

    // Export progress is mirror state: the engine reports an export through a
    // progress callback, and there is no export status in PlayerSnapshot yet.
    bool exportRunning = false;
    std::wstring exportOutput;
    QString exportStatus;
    engine::PlayerOptions options;

    // The export job manager is the real thing: state, progress and encoded
    // counts come from its snapshot.
    engine::ExportJobManager exportJob;
    QmlExportQueueModel exportQueue{exportJob};
    FilePreviewPlayer filePreview;
    int exportContainer=0;
    uint64_t exportNotifiedBatch=0;
    // Unfinished conversions of the last session, offered back on the conversion page.
    QJsonArray exportRestore;
    QByteArray savedExportQueue;
    QTimer* exportSaveTimer=nullptr;
    // Play first (exportPausesForPlay): the export pauses while a capture plays and resumes after it stops.
    bool exportAutoPaused=false, exportPlayOverride=false;
    qint64 exportPlaySince=0, exportIdleSince=0, exportPauseRequestAt=0;
    engine::ExportJobSnapshot exportSnapshot;
    engine::ExportOutputPreset exportOutputPreset = engine::ExportOutputPreset::Source;
    bool exportDlssFg = false;
    bool exportHevc = false;
    // Default: VBR at 8 Mbps (field request 2026-10-02); CQ stays one tap away.
    uint32_t exportBitrateMbps = 8;
    sink::ExportRateControl exportRateControl = sink::ExportRateControl::Vbr;
    int exportResolutionIndex = -1;
    double exportTrimStartSeconds = 0.0;
    double exportTrimEndSeconds = 0.0;
    std::wstring exportPresetName;
    std::wstring lastAppliedPresetName;
    std::unique_ptr<engine::PresetEntry> partialPresetBaseline;
    QString initialPageOverride;
    QString currentPage;
    std::wstring captureDevice;

    QTimer* timer = nullptr;
    ExitAction exitAction = ExitAction::None;
    bool exiting = false;

    // Where the user's own files live (the facade resolves the same default).
    std::filesystem::path dataDir;
    QVariantMap prefs;
    // FrameDoubler (todo P3-2): the HUD detection's last frame, saved once per run for the box editor.
    QString hudPreviewPath;
    uint64_t hudPreviewRevision = 0;
    // Live recording state published by the engine (see LiveRecorder.h).
    QVariantMap virtualCameraState;
    QTimer* cameraTimer=nullptr;
    QVariantMap recordingState;
    engine::clipmarks::Book recordingMarkers;
    std::map<QString, std::jthread> captureClipJobs;
    QThreadPool captureClipPreviewPool;
    uint64_t recordingStartedNotified = 0;
    uint64_t recordingSaved = 0;   // LiveRecorder's finished-file counter already announced
    QVariantMap replayState;       // the instant replay buffer (#103)
    uint64_t replaySaved = 0;      // its saved-clip counter already announced
    QVariantList microphones;      // recording endpoints, {id, label}
    QString microphoneNotice;      // the microphone failure last announced
    // Pro audio tab level check: holds the microphone open while no recorder does.
    std::shared_ptr<engine::MicrophoneSink> microphoneCheck;
    std::wstring microphoneCheckId;
    int microphoneCheckHolders = 0;  // level meters on screen
  // Custom: the display whose HDR curve is currently applied (see syncHdrDisplayProfile).
  QString hdrProfileDisplay;
  // Custom: the title whose curve is currently applied (see syncHdrTitleProfile).
  QString hdrTitleApplied;
  HMONITOR hdrIdentityMonitor=nullptr;
  QString hdrIdentityKey;
  bool hdrRestoring=false,hdrCoverageObserved=false,hdrMemoryDirty=false;
  QTimer* hdrMemorySaveTimer=nullptr;
  // Custom: how many remembered titles survive; the oldest fall off first.
  int kHdrTitleProfileLimit = 60;
    QString lastScreenshot;
    QString pendingScreenshot;
    qint64 pendingScreenshotDeadline=0;
    bool holdKeyDown = false;
    // The last key the shortcut map was offered (ShortcutOverride), named in the
    // record trigger log: field report 2026-11-08 of recording that toggled on
    // and off with nothing in the log saying which key or button did it.
    struct ShortcutKeySeen {
        int key = 0, modifiers = 0;
        quint32 virtualKey = 0, scanCode = 0;
        bool autoRepeat = false;
        qint64 atMs = 0;
        QString window;
    } lastShortcutKey;
    int positionTicks = 0;
    // A reopened file resumes here once its session is running.
    uint64_t resumeSession = 0;
    double resumeAt = 0;
    std::vector<sink::RenderEndpoint> audioEndpoints;
    // --- capture connection (P4-e) ---
    struct CaptureQuery { int kind = 0; std::wstring device,requestedResolution; std::vector<source::CaptureDevice> video, audio; std::vector<source::CaptureFormat> formats;source::CaptureFormatQueryInfo info; bool virtualAudioInstalled=false; };
    std::future<CaptureQuery> captureQuery;
    struct CaptureAudioProbe { std::wstring path; bool audio; uint64_t generation; unsigned channels; };
    std::future<CaptureAudioProbe> captureAudioProbe;
    uint64_t captureDeviceListGeneration = 0;
    std::optional<std::pair<int,std::wstring>> captureNextQuery;
    bool captureBusy = false, captureListed = false, captureResumePending = false;
    bool captureDriverSettingsOpen = false;
    bool captureQueryTimedOut = false;
    std::chrono::steady_clock::time_point captureQueryStarted{};
    std::wstring captureDriverFormatKey;
    int captureQueryKind = 0;   // 0 device list, 1 formats, 2 formats then connect (continue)
    std::vector<source::CaptureDevice> captureVideo, captureAudio;
    std::vector<source::CaptureFormat> captureFormatList;
    // The capture dialog's lists are built once per input. QML re-reads a list property on
    // every element access (Qt 6 sequence references), so a getter that rebuilt the list
    // made `.find()` and VSelect quadratic: 15474 formats hung the interface (logs(18)).
    // Each cache is checked against what it was built from, not reset by captureChanged:
    // QML bindings receive a notify signal before any ordinary connection does.
    uint64_t captureFormatGeneration = 0;   // bumped whenever captureFormatList is replaced
    int uiDeviceGeneration = 0;   // interface scene graphs recreated after a lost device
    // One automatic capture-card reconnect after the GPU stopped completing work. Field
    // logs 56: after the hang and driver reset the session just ended; reconnecting by hand
    // ran smoothly again. A second GPU failure within ten minutes is left to the user.
    uint64_t gpuReconnectSession = 0;
    std::chrono::steady_clock::time_point gpuReconnectDue{}, gpuReconnectLast{};
    // Network sources (#48): damaged data is concealed or skipped without a word per packet;
    // the user hears about it once in a while, and about a successful reconnect.
    uint64_t netNoticeSession = 0, netLossReported = 0;
    uint32_t netReconnectsReported = 0;
    std::chrono::steady_clock::time_point netLossNoticeAt{};
    struct CaptureListCache { bool valid = false; uint64_t generation = 0; QString language; std::wstring a, b; QVariantList list; };
    CaptureListCache captureFormatsCache, captureResolutionCache, captureRateCache, capturePixelCache;
    CaptureListCache captureSharperCache;   // FrameDoubler (from PushFPS, todo P3-5): source/FdCaptureSharper.h
    // Settings → 组件与许可. Read once and on refreshComponentList(): the property used to
    // notify with every engine snapshot, so each 60 Hz tick re-read the manifest and
    // rebuilt the page's 49 rows (audit 2026-10-15 B5).
    QVariantList componentList; bool componentListRead = false;
    ModelAssets* runtimeInstaller = nullptr; // FrameDoubler: NVIDIA runtime download (RuntimeInstall.cpp).
    bool runtimeFromVeyra = true, runtimeBackupTried = false;
    bool runtimeInstalled = false, runtimeChecked = false;
    // Current: the release this build downloads; legacy: the 3.0.0 runtime (DLSS SR 310.7).
    bool runtimeCurrent = false, runtimeLegacy = false, runtimeUpdating = false, runtimeUpdateAtStart = false;
    bool liveCompanionCap = false;   // updateLiveCompanionCompat
    int captureHiddenRates = 0;   // set with captureRateCache
    template <class Build> const QVariantList& captureList(CaptureListCache& cache, const std::wstring& a, const std::wstring& b, Build&& build) {
        const QString language = i18n::current();
        if (!cache.valid || cache.generation != captureFormatGeneration || cache.language != language || cache.a != a || cache.b != b) {
            cache.list = build();
            cache.valid = true; cache.generation = captureFormatGeneration; cache.language = language; cache.a = a; cache.b = b;
        }
        return cache.list;
    }
    std::wstring captureFormatKey;
    std::wstring captureResolutionChoice, captureRateChoice;
    std::wstring captureRequestedResolution;
    int captureAudioChoice = source::kCaptureAudioDisabled;
    unsigned captureAudioChannels = 0;
    bool captureAutoConnect = false;   // FrameDoubler: connect the found card once its formats are read
    bool captureVirtualAudioInstalled = false;
    VirtualCaptureAudioSetup* captureVirtualAudioSetup = nullptr;
    bool captureAudioMissing = false;
    unsigned captureColor = 0;
    double captureFps = 0;
    QString captureStatus;
    ui::CapturePreferences capturePrefs;
    mutable std::wstring dolbyCheckedDevice;
    mutable bool dolbyCard = false, dolbySdk = false, dolbyInputOff = false;
    // --- screen capture ---
    QSize screenFitClient, screenFitImage;
    double screenFitAspect = -1;
    sink::ActiveRenderEndpoint audioActive;
    sink::HdmiBitstreamState hdmiState;
    int audioPollTicks = 0;
    // --- protection drawing (#8) ---
    QString protDraw;                         // "" | rect | ellipse
    bool protExclusion=false;
    HWND protOverlay = nullptr;
    int exclusionSelected = -1;
    bool exclusionDragging = false;
    engine::ProtectionRect exclusionOriginal{}, exclusionPreview{};
    std::pair<float,float> exclusionDragStart{};
    QVariantList maskOverlayGeometry; // Repaint only when view, geometry or selection changes.
    // --- performance orbs / status light (#13) ---
    ui::live_status::DashboardHistory history;
    int historyTicks = 0;
    QString runStatus, runLevel, runDetail, runAction, runHint;
    QStringList runOptions;
    double effectiveOutputFps=-1;
    // FG output hint for the 倍率 row; 可变刷新 level (gfx::vrrLevel) of the
    // presenting monitor, or of the main window's monitor while idle.
    QString fgDisplayHint;
    int vrrState=0;
    // The shown monitor's Windows HDR (-1 unknown) and refresh rate.
    int displayHdr=-1;double displayRefreshHz=0;
    // 刷新显示器状态: the display generation it asked for, until the shown monitor
    // answers (displayChecking also covers any query in flight).
    bool displayChecking=false,displayRecheckPending=false,displayChanged=false;
    uint64_t displayRecheckGeneration=0;
    std::chrono::steady_clock::time_point displayRecheckSince{};
    DisplayEventFilter displayEventFilter;
    std::atomic<double> gpuUtil{-1.0};
    // Hardware adapters in Windows' high-performance order (discrete first). The
    // sampler only counts engines of the adapter whose LUID is in gpuMonitorLuid
    // (0: every adapter, the old behaviour, used only when none was found).
    struct GpuAdapter { QString id, name; uint32_t luidHigh = 0, luidLow = 0; };
    std::vector<GpuAdapter> gpuAdapters;
    std::atomic<uint64_t> gpuMonitorLuid{0};
    QString gpuMonitorName;
    // LUIDs that have "GPU Engine" counter instances. DXGI can list one physical GPU
    // twice (a virtual display driver such as GameViewer's exposes a second adapter
    // with the GPU's own name); only the real one has engines to measure.
    static std::set<uint64_t> gpuEngineLuids() {
        std::set<uint64_t> found;
        DWORD counterBytes = 0, instanceBytes = 0;
        if (PdhEnumObjectItemsW(nullptr, nullptr, L"GPU Engine", nullptr, &counterBytes, nullptr, &instanceBytes, PERF_DETAIL_WIZARD, 0) != PDH_MORE_DATA)
            return found;
        std::vector<wchar_t> counters(counterBytes + 1), instances(instanceBytes + 1);
        if (PdhEnumObjectItemsW(nullptr, nullptr, L"GPU Engine", counters.data(), &counterBytes, instances.data(), &instanceBytes, PERF_DETAIL_WIZARD, 0) != ERROR_SUCCESS)
            return found;
        for (const wchar_t* name = instances.data(); *name; name += wcslen(name) + 1) {
            unsigned high = 0, low = 0;
            if (const wchar_t* at = wcsstr(name, L"luid_"); at && swscanf_s(at, L"luid_0x%x_0x%x", &high, &low) == 2)
                found.insert(uint64_t(high) << 32 | low);
        }
        return found;
    }
    void enumerateGpuAdapters() {
        Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
        if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) return;
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        std::vector<DXGI_ADAPTER_DESC1> hardware;
        for (UINT i = 0; SUCCEEDED(factory->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(adapter.ReleaseAndGetAddressOf()))); ++i) {
            DXGI_ADAPTER_DESC1 d{};
            if (FAILED(adapter->GetDesc1(&d)) || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) || d.VendorId == 0x1414) continue;
            hardware.push_back(d);
        }
        // The PDH listing is slow (0.4-0.8 s) and only needed to tell several adapters apart.
        const auto measured = hardware.size() > 1 ? gpuEngineLuids() : std::set<uint64_t>{};
        for (const auto& d : hardware) {
            const uint64_t luid = uint64_t(uint32_t(d.AdapterLuid.HighPart)) << 32 | d.AdapterLuid.LowPart;
            if (!measured.empty() && !measured.count(luid)) {
                framedoubler::log::info("perf", std::format("gpu adapter skipped (no engine counters) luid={:08X}:{:08X} {}", uint32_t(luid >> 32), uint32_t(luid),
                    QString::fromWCharArray(d.Description).toStdString()));
                continue;
            }
            // LUIDs change at every boot, so the saved choice is vendor:device:subsystem,
            // with an ordinal for two identical cards.
            QString id = QStringLiteral("%1:%2:%3").arg(d.VendorId, 4, 16, QLatin1Char('0')).arg(d.DeviceId, 4, 16, QLatin1Char('0')).arg(d.SubSysId, 8, 16, QLatin1Char('0'));
            int same = 0;
            for (const auto& a : gpuAdapters) if (a.id.section('#', 0, 0) == id) ++same;
            if (same) id += QStringLiteral("#%1").arg(same);
            gpuAdapters.push_back({id, QString::fromWCharArray(d.Description).trimmed(), uint32_t(d.AdapterLuid.HighPart), d.AdapterLuid.LowPart});
            framedoubler::log::info("perf", std::format("gpu adapter {} id={} luid={:08X}:{:08X} dedicatedMiB={}", gpuAdapters.size() - 1,
                id.toStdString(), uint32_t(d.AdapterLuid.HighPart), d.AdapterLuid.LowPart, d.DedicatedVideoMemory >> 20));
        }
    }
    // The monitored GPU also computes when 设置 -> "同时用这块显卡运算" is on
    // and a specific GPU (not 自动) is chosen; otherwise the default order.
    QString computeGpuName;
    uint64_t computeLuid = 0;
    void applyComputeGpu() {
        const QString wanted = prefString("monitorGpu");
        const GpuAdapter* chosen = nullptr;
        for (const auto& a : gpuAdapters) if (!wanted.isEmpty() && a.id == wanted) chosen = &a;
        const bool follow = prefBool("computeOnMonitorGpu", false) && chosen;
        computeLuid = follow ? (uint64_t(chosen->luidHigh) << 32 | chosen->luidLow) : 0;
        computeGpuName = follow ? chosen->name : QString();
        gfx::setPreferredAdapterLuid(computeLuid);
        framedoubler::log::info("perf", std::format("compute gpu follow={} wanted={} using={}", follow, wanted.isEmpty() ? "auto" : wanted.toStdString(),
            follow ? chosen->name.toStdString() : "default order (highest-performance adapter)"));
    }
    void resolveGpuMonitor() {
        const QString wanted = prefString("monitorGpu");
        const GpuAdapter* chosen = gpuAdapters.empty() ? nullptr : &gpuAdapters.front();
        for (const auto& a : gpuAdapters) if (!wanted.isEmpty() && a.id == wanted) chosen = &a;
        gpuMonitorLuid = chosen ? (uint64_t(chosen->luidHigh) << 32 | chosen->luidLow) : 0;
        gpuMonitorName = chosen ? chosen->name : QString();
        framedoubler::log::info("perf", std::format("gpu monitor wanted={} using={}", wanted.isEmpty() ? "auto" : wanted.toStdString(),
            chosen ? chosen->name.toStdString() : "all adapters"));
    }
    double gpuPublished = -2.0;
    double rateRatio = -1.0;
    std::deque<double> frameTimes;           // frame interval ms, newest last
    // --- design gap: presentation, compare, aspect ---
    engine::PresentationSettings presentation;
    int compareMode = 0;
    bool compareBase = false;
    double compareSplit = 0.5;
    int aspectMode = 0, aspectApplied = 0;
    uint64_t aspectSession = 0;
    std::jthread gpuSampler;                 // joined before gpuUtil goes away
    std::filesystem::path prefsFile() const { return dataDir / L"qml-preferences.v1.json"; }
    // The file exists but was not read (locked by antivirus/OneDrive, or damaged):
    // saving the in-memory defaults would replace every saved setting with them.
    bool prefsUnreadable = false;
    static constexpr int maxGameSubSize = 4;
    void loadPrefs() {
        QFile file(QString::fromStdWString(prefsFile().wstring()));
        if (!file.exists()) return;
        if (!file.open(QIODevice::ReadOnly)) {
            prefsUnreadable = true;
            framedoubler::log::warn("ui-prefs", "qml preferences unreadable; defaults used, file kept, saving disabled this session");
            return;
        }
        QJsonParseError error{};
        const auto doc = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isObject()) {
            prefsUnreadable = true;
            framedoubler::log::warn("ui-prefs", "qml preferences damaged; defaults used, file kept, saving disabled this session");
            return;
        }
        prefs = doc.object().toVariantMap();
        if (auto size = prefs.find(QStringLiteral("gameSubSize")); size != prefs.end())
            size.value() = qBound(0, size.value().toInt(), maxGameSubSize);
        if (auto pos = prefs.find(QStringLiteral("captionBottomSpace")); pos != prefs.end())
            pos.value() = qBound(-8, pos.value().toInt(), 15);
        const auto legacyLanguage = prefs.take(QStringLiteral("gameSubDisplay"));
        for (const auto& key : {QStringLiteral("gameSubPoliceDisplay"), QStringLiteral("gameSubRadioDisplay"),
                                QStringLiteral("gameSubMusicDisplay"), QStringLiteral("gameSubNpcDisplay")}) {
            const auto mode = prefs.value(key, legacyLanguage).toString();
            prefs.insert(key, mode == u"original" ? QStringLiteral("original") : QStringLiteral("translated"));
        }
        prefs.remove(QStringLiteral("fdSignalAdviceUndo"));
        if (!prefs.contains(QStringLiteral("gameSpeechPosition")) && prefs.contains(QStringLiteral("gameSubPosition")))
            prefs.insert(QStringLiteral("gameSpeechPosition"), prefs.value(QStringLiteral("gameSubPosition")));
        // Keys saved by 3.0.0 carry PushFPS's "push" prefix.
        for (const auto& key : prefs.keys()) {
            if (key.size() < 5 || !key.startsWith(u"push") || !key.at(4).isUpper()) continue;
            const QString renamed = QStringLiteral("fd") + key.mid(4);
            if (!prefs.contains(renamed)) prefs.insert(renamed, prefs.value(key));
            prefs.remove(key);
        }
        // Interface paths are case-insensitive; a disconnected target stays saved.
        const auto target = prefs.find(QStringLiteral("fullscreenDisplay"));
        if (target != prefs.end()) target.value() = target->toString().trimmed().toCaseFolded();
    }
    bool savePrefs() {
        if (prefsUnreadable) return false;
        const QString path = QString::fromStdWString(prefsFile().wstring());
        // A fresh data directory may not exist yet: the first preference saved
        // on a new profile used to fail and was silently kept only in memory.
        std::error_code ec;
        std::filesystem::create_directories(prefsFile().parent_path(), ec);
        if(ec)return false;
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly)) return false;
        auto saved = QJsonObject::fromVariantMap(prefs);
        saved.remove(QStringLiteral("fdSignalAdviceUndo"));
        const auto bytes = QJsonDocument(saved).toJson(QJsonDocument::Indented);
        if (file.write(bytes) != bytes.size()) return false;
        return file.commit();
    }
    void storePresetPreferences(const engine::PresetEntry& entry, const engine::EnhancementSettings& settings) {
        if (entry.contents & engine::presetContentMask(engine::PresetContent::Audio)) {
            prefs[QStringLiteral("audioSync")] = int(settings.audioSync);
            prefs[QStringLiteral("audioOffsetMs")] = settings.audioOffsetMs;
        }
        if (entry.flow && (entry.contents & engine::presetContentMask(engine::PresetContent::Flow)))
            prefs[QStringLiteral("contentRate")] = int(settings.content);
        if (entry.fgOptions && (entry.contents & engine::presetContentMask(engine::PresetContent::FrameGeneration))) {
            prefs[QStringLiteral("edgeAegis")] = settings.fgMotionRefine;
            prefs[QStringLiteral("dlssgPerformance")] = settings.dlssgLite;
            prefs[QStringLiteral("vfgAutoRegulate")] = settings.vfgAutoRegulate;
            prefs[QStringLiteral("vfgDirectMl")] = settings.vfgDirectMl;
            prefs[QStringLiteral("vfgFlowResolution")] = int(settings.vfgFlowResolution);
            prefs[QStringLiteral("fgAntiFlicker")] = settings.fgAntiFlicker;
            prefs[QStringLiteral("fgAdaptive")] = settings.fgAdaptive;
            prefs[QStringLiteral("pacingRepair")] = settings.pacingRepair;
            prefs[QStringLiteral("hudLock")] = settings.hudLock;
        }
    }
    void rememberAppliedPreset(const std::wstring& name) {
        lastAppliedPresetName=name;
        const auto key=QStringLiteral("lastAppliedPresetName");
        if(name.empty())prefs.remove(key);
        else prefs[key]=utf8Of(name);
        if(!savePrefs())framedoubler::log::warn("ui-prefs","last applied preset not saved");
    }
    int prefInt(const char* key, int fallback) const { return prefs.contains(key) ? prefs.value(key).toInt() : fallback; }
    bool prefBool(const char* key, bool fallback) const { return prefs.contains(key) ? prefs.value(key).toBool() : fallback; }
    QString prefString(const char* key) const { return prefs.value(key).toString(); }
    int suggestedCaptureAudio() const {
        const auto video=std::find_if(captureVideo.begin(),captureVideo.end(),[this](const auto& d){return d.path==captureDevice;});
        if(video==captureVideo.end())return source::kCaptureAudioDisabled;
        if(const auto pnp=source::CaptureCardSource::recommendPnpCaptureAudio(video->path,captureAudio)){
            framedoubler::log::info("capture-audio-match",std::format("PnP input={} wasapi={}",*pnp,captureAudio[size_t(*pnp)].wasapi));
            return *pnp;
        }
        // Elgato: the audio filter on the same PCI instance, or the one input named for a unique model.
        if(const auto elgato=source::CaptureCardSource::recommendElgatoCaptureAudio(video->path,captureVideo,captureAudio))return *elgato;
        // AVerMedia: the card's own inputs by device tree, whatever they are named.
        if(const auto card=source::avermedia::findDolbyCard(video->path)){
            int pick=source::kCaptureAudioDisabled;
            for(size_t k=0;k<captureAudio.size();++k){
                const auto& input=captureAudio[k];
                if(input.wasapi||input.virtualSpeaker||!source::avermedia::ownsAudioInput(*card,input.path))continue;
                if(pick<0||source::avermedia::isIecEndpointName(captureAudio[size_t(pick)].name))pick=int(k);
            }
            if(pick>=0)return pick;
        }
        std::vector<source::SuggestInput> inputs;
        inputs.reserve(captureAudio.size());
        for(const auto& audio:captureAudio)inputs.push_back({audio.name,audio.wasapi,audio.virtualSpeaker});
        return source::suggestCaptureAudio(video->name,video->hasEmbeddedAudio,inputs);
    }
    void restoreCaptureForm() {
        captureFps=capturePrefs.requestedFps;
        captureColor=capturePrefs.colorForDevice(captureDevice);
        captureAudioChoice=source::kCaptureAudioDisabled;
        captureAudioChannels=0;
        captureAudioMissing=false;
        if(capturePrefs.audioMode==source::kCaptureAudioFromVideoDevice){
            captureAudioChoice=source::kCaptureAudioFromVideoDevice;
            if(!source::decklink::isPath(captureDevice))captureAudioChannels=capturePrefs.audioChannels;
        }
        else if(source::captureAudioIsWasapi(capturePrefs.audioMode)){
            captureAudioChoice=suggestedCaptureAudio();
            captureAudioMissing=captureAudioChoice==source::kCaptureAudioDisabled;
        }
        else if(!capturePrefs.audioPath.empty()){
            captureAudioMissing=true;
            captureAudioChannels=capturePrefs.audioChannels;
            for(size_t k=0;k<captureAudio.size();++k)
                if(captureAudio[k].path==capturePrefs.audioPath&&captureAudio[k].audioMode()==capturePrefs.audioMode){
                    captureAudioChoice=int(k);captureAudioMissing=false;break;
                }
            // Windows can re-create an input under a new id (AVerMedia multichannel toggle).
            const auto name=prefString("captureAudioName").toStdWString();
            if(captureAudioMissing&&!name.empty()){
                int match=-1;
                for(size_t k=0;k<captureAudio.size();++k)
                    if(captureAudio[k].name==name&&captureAudio[k].audioMode()==capturePrefs.audioMode)match=match<0?int(k):-2;
                if(match>=0){captureAudioChoice=match;captureAudioMissing=false;framedoubler::log::info("capture-ui","saved audio input found by name under a new id");}
            }
        }
    }
    unsigned captureSurroundChannelCounts() const {
        if(captureAudioChoice==source::kCaptureAudioFromVideoDevice){
            const auto device=std::find_if(captureVideo.begin(),captureVideo.end(),[this](const auto& d){return d.path==captureDevice;});
            return device!=captureVideo.end()?device->surroundChannelCounts:0;
        }
        if(captureAudioChoice>=0&&size_t(captureAudioChoice)<captureAudio.size())
            return captureAudio[size_t(captureAudioChoice)].surroundChannelCounts;
        return 0;
    }
    bool persistCaptureSelection(bool explicitFormat = false) {
        if(captureDevice.empty())return true; // Disconnecting a card must retain it.
        const bool sameDevice=capturePrefs.videoPath==captureDevice;
        capturePrefs.videoPath=captureDevice;
        // An unavailable saved type has no active selection. Editing another
        // control must retain its key until the user explicitly picks a new type.
        if(explicitFormat||!captureFormatKey.empty()||!sameDevice)capturePrefs.formatKey=captureFormatKey;
        if(explicitFormat){
            // A partial form is a deliberate choice too. Keep it without
            // upgrading capture-preferences.v1 or inventing a concrete format.
            prefs["captureDraftDevice"]=utf8Of(captureDevice);
            prefs["captureDraftResolution"]=utf8Of(captureResolutionChoice);
            prefs["captureDraftRate"]=utf8Of(captureRateChoice);
            if(!savePrefs())return false;
        }
        capturePrefs.colorOverride=captureColor;capturePrefs.requestedFps=captureFps;
        if(capturePrefs.deviceColors.size()<128||capturePrefs.deviceColors.contains(captureDevice))capturePrefs.deviceColors[captureDevice]=captureColor;
        if(!captureAudioMissing){
            const auto* audio=captureAudioChoice>=0&&size_t(captureAudioChoice)<captureAudio.size()?&captureAudio[size_t(captureAudioChoice)]:nullptr;
            capturePrefs.audioPath=audio?audio->path:std::wstring{};
            capturePrefs.audioMode=audio?audio->audioMode():captureAudioChoice;
            const auto name=audio?QString::fromStdWString(audio->name):QString();
            if(prefString("captureAudioName")!=name){prefs["captureAudioName"]=name;if(!savePrefs())framedoubler::log::warn("capture-ui","audio input name not saved");}
        }
        capturePrefs.audioChannels=captureAudioChannels;
        if(ui::CapturePreferenceStore(dataDir).save(capturePrefs))return true;
        framedoubler::log::error("capture-ui","capture settings could not be saved");return false;
    }
    Impl(engine::EngineController& e, std::filesystem::path dataDirectory)
        : engine(e), facade(e, dataDirectory),
          dataDir(dataDirectory.empty() ? runtime::userDataDirectory() : dataDirectory) {
        // Same high-performance DXGI ordering as the engine. This only seeds a
        // fresh session; loading saved settings below preserves manual choices.
        gfx::ComPtr<IDXGIFactory6> factory;
        if(SUCCEEDED(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)))) {
            gfx::ComPtr<IDXGIAdapter1> adapter;
            for(UINT i=0;SUCCEEDED(factory->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter)));++i) {
                DXGI_ADAPTER_DESC1 desc{};
                if(FAILED(adapter->GetDesc1(&desc))||(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE))continue;
                auto initial=facade.pendingSettings();
                initial.nrRuntime=engine::NrRuntime::Ampere;
                // A fresh profile starts on NVIDIA VFG with frame generation off. Where VFG
                // cannot run, disableUnavailableEffects() falls back to DLSS FG.
                initial.frameGenerationBackend=engine::FrameGenerationBackend::Vfg;
                facade.setPending(initial);
                framedoubler::log::info("nr-default",std::format("adapter={} selected={}",utf8Of(std::wstring(desc.Description)).toStdString(),engine::nrRuntimeName(initial.nrRuntime)));
                break;
            }
        }
        chain = engine::toChain(facade.pendingSettings());
        acceptedChain = chain;
        draftGlobals = engine::ChainGlobalSettings::capture(facade.pendingSettings());
        session = engine::ChainSession::initial(facade.pendingSettings());
        savedSession = session;
        validation = engine::validateChain(chain);
        options = engine::PlayerOptions::from(facade.pendingSettings());
    }

    std::optional<engine::EnhancementSettings> exportSettings(QString& error) const {
        if (exportOutputPreset != engine::ExportOutputPreset::Custom) {
            engine::EnhancementSettings settings;
            settings.multiplier = 2;
            settings.frameGenerationBackend = exportDlssFg ? engine::FrameGenerationBackend::Dlss : engine::FrameGenerationBackend::Vfg;
            settings.vfgDirectMl = prefBool("vfgDirectMl", false);
            return settings;
        }
        if (chain.mode == engine::ChainMode::Node) {
            error = QObject::tr("节点链尚未接入导出执行器，请切换列表模式后导出");
            return std::nullopt;
        }
        auto settings = facade.pendingSettings();
        engine::fromChain(chain, settings);
        if (!exportPresetName.empty()) {
            const auto& entries = facade.presets().entries();
            const auto preset = std::find_if(entries.begin(), entries.end(), [this](const auto& entry) {
                return entry.name == exportPresetName;
            });
            if (preset == entries.end()) {
                error = QObject::tr("导出预设已不存在，请重新选择");
                return std::nullopt;
            }
            if (preset->kind != engine::ChainMode::List) {
                error = QObject::tr("节点预设尚未接入导出执行器");
                return std::nullopt;
            }
            engine::PresetLibrary::apply(*preset, settings);
        }
        settings.opticalFlowBackend = restoredOpticalFlow(settings.opticalFlowBackend);
        settings.multiplier = 2;
        settings.frameGenerationBackend = exportDlssFg ? engine::FrameGenerationBackend::Dlss : engine::FrameGenerationBackend::Vfg;
        settings.vfgDirectMl = prefBool("vfgDirectMl", false);
        settings.exportBitrateMbps = exportBitrateMbps;
        if (exportResolutionIndex >= 0) {
            settings.sr = exportResolutionIndex != 0;
            if (settings.sr) {
                switch (exportResolutionIndex) {
                case 1: settings.srTarget = pipeline::SrTarget::Qhd; break;
                case 2: settings.srTarget = pipeline::SrTarget::Uhd4K; break;
                case 3: settings.srTarget = pipeline::SrTarget::Uhd8K; break;
                case 4: settings.srTarget = pipeline::SrTarget::Uhd5K; break;
                case 5: settings.srTarget = pipeline::SrTarget::Uhd6K; break;
                case 6: settings.srTarget = pipeline::SrTarget::Uhd7K; break;
                default: break;
                }
            }
        }
        if (exportRateControl != sink::ExportRateControl::Cq && !exportBitrateMbps) {
            error = QObject::tr("CBR/VBR 需要指定码率");
            return std::nullopt;
        }
        if (const auto why = settings.validate(); !why.empty()) {
            framedoubler::log::warn("export-settings", std::format("invalid: {} bitrateMbps={}", why, settings.exportBitrateMbps));
            error = QObject::tr("导出设置无效：%1").arg(utf8Of(why));
            return std::nullopt;
        }
        if (const auto why = unavailableEffects(settings); !why.isEmpty()) {
            error = QObject::tr("导出设置无效：%1").arg(why);
            return std::nullopt;
        }
        return settings;
    }

    engine::ChainSession currentSession() const {
        auto current = session;
        current.originalHalfRate = facade.pendingSettings().content == engine::ContentRate::Capture60To30Original;
        current.active = chain.mode;
        current.initialized[size_t(chain.mode)] = true;
        current.configurations[size_t(chain.mode)] = engine::ChainConfiguration::capture(
            activeRuntime(), facade.pendingSettings(), nrIndex(), colourIndex());
        // Custom: the static HDR output tuning does not travel through the runtime
        // configuration yet, so take it straight from the draft globals at the point
        // the session is built. Without this the values took effect and then came
        // back as defaults on the next start.
        current.configurations[size_t(chain.mode)].hdrCurve = draftGlobals.hdrCurve;
        current.configurations[size_t(chain.mode)].hdrMetadata = draftGlobals.hdrMetadata;
        if (chain.mode == engine::ChainMode::Node) {
            auto document = std::make_shared<engine::NodeEditorDocument>();
            document->nodes = chain; document->layout = layout; document->globals = draftGlobals;
            current.configurations[size_t(chain.mode)].editor = std::move(document);
        }
        return current;
    }

    bool persistSession() {
        const auto current = currentSession();
        if (current == savedSession) return true;
        if (!facade.saveChainSession(current)) return false;
        session = savedSession = current;
        return true;
    }

    bool poll() {
        const auto before=facade.pendingSettings();
        auto frame = facade.poll();
        const auto restored=facade.pendingSettings();
        const bool fgRollback=before.frameGenerationBackend!=restored.frameGenerationBackend||before.multiplier!=restored.multiplier||
            before.vfgQuality!=restored.vfgQuality||before.vfgAutoRegulate!=restored.vfgAutoRegulate;
        const bool nrRollback=before.nrRuntime!=restored.nrRuntime;
        if(nrRollback) {
            for(auto* c:{&chain,&acceptedChain})for(uint32_t i=0;i<c->nodeCount;++i)
                if(c->nodes[i].type==engine::EffectType::NrEnhance)c->nodes[i].nr.runtime=restored.nrRuntime;
        }
        if(fgRollback){
            const auto restoreFg=[&](engine::EffectChain& value){
                if(restored.multiplier>1)value.fgMultiplier=restored.multiplier;
                for(uint32_t i=0;i<value.nodeCount;++i)
                    if(value.nodes[i].type==engine::EffectType::FrameGeneration)value.nodes[i].enabled=restored.multiplier>1;
            };
            restoreFg(chain);restoreFg(acceptedChain);
            if(draftGlobals.fgBackend==before.frameGenerationBackend)draftGlobals.fgBackend=restored.frameGenerationBackend;
            if(draftGlobals.vfgQuality==before.vfgQuality)draftGlobals.vfgQuality=restored.vfgQuality;
            // A switch the engine turned off stays off at the next start.
            if(before.vfgAutoRegulate&&!restored.vfgAutoRegulate&&prefs.value(QStringLiteral("vfgAutoRegulate")).toBool()){
                prefs[QStringLiteral("vfgAutoRegulate")]=false;savePrefs();
            }
            options=engine::PlayerOptions::from(restored,engine::runtimeOrder(acceptedChain));
            if(before.frameGenerationBackend==engine::FrameGenerationBackend::Vfg&&!frame.snapshot.backendWarning.empty())
                fgNotice=uiText(frame.snapshot.backendWarning);
        }
        if (!frame.changed && haveSnapshot) return fgRollback||nrRollback;
        snapshot = frame.snapshot;
        publishedRevision = frame.revision;
        haveSnapshot = true;
        if (openingSource && openingSessionId != 0 && snapshot.sessionId == openingSessionId &&
            (snapshot.running || snapshot.image || snapshot.failed ||
             snapshot.transport == engine::TransportState::Empty ||
             snapshot.transport == engine::TransportState::Stopping))
            openingSource = false;
        return fgRollback||nrRollback;
    }

    // The chain is the source of truth for the stage settings; every commit
    // writes it back over the struct so the two can never disagree.
    bool commit(engine::EnhancementSettings settings) {
        settings.content=engine::currentContentRate(settings.content);
        // Custom: the static HDR output tuning belongs to neither transaction, so
        // keep the draft globals in sync in BOTH modes. Only the node branch below
        // refreshed them, which is why a change made in list mode took effect and
        // then came back as a default after a restart (the session capture reads the
        // tuning from the draft globals).
        draftGlobals.hdrCurve = settings.hdrCurve;
        draftGlobals.hdrMetadata = settings.hdrMetadata;
        if (chain.mode == engine::ChainMode::Node) {
            const auto previous = facade.pendingSettings();
            const auto oldGlobals = draftGlobals;
            draftGlobals = engine::ChainGlobalSettings::capture(settings);
            // Non-node controls (e.g. audio) may still change while a wire is
            // incomplete. Keep runtime globals separate from that transaction.
            // Custom: HDR brightness is one of those controls - it is not part of a
            // node edit, so the restore below must not put the previous value back
            // (field report: a new target peak took effect and then reverted on the
            // next start, because this line overwrote it before the session was
            // captured).
            facade.setPending(settings);
            if (revalidate(true, &previous)) return true;
            draftGlobals = oldGlobals; facade.setPending(previous);
            revalidate();
            return false;
        }
        const auto& runtime = activeRuntime();
        engine::fromChain(runtime, settings);
        if (const auto reason = unavailableEffects(settings); !reason.isEmpty()) {
            framedoubler::log::warn("effect-availability", reason.toStdString());
            return false;
        }
        if(!facade.applySettings(settings,engine::runtimeOrder(runtime)))return false;
        options = engine::PlayerOptions::from(settings,engine::runtimeOrder(runtime));
        return true;
    }

    bool revalidate(bool apply=false, const engine::EnhancementSettings* prior=nullptr) {
        auto projected = std::make_unique<engine::EffectChain>(chain);
        bool incomplete = false;
        if (chain.mode == engine::ChainMode::Node) {
            validation = layout.validate(chain);
            if (!validation.accepted) return false;
            // Even detached controls must obey the persistent parameter contract.
            auto check = std::make_unique<engine::ChainConfiguration>(
                engine::ChainConfiguration::capture(acceptedChain, facade.pendingSettings()));
            auto document = std::make_shared<engine::NodeEditorDocument>();
            document->nodes = chain; document->layout = layout; document->globals = draftGlobals; check->editor = document;
            if (!check->valid()) { validation = {false, "节点参数无效，未提交"}; return false; }
            validation = layout.project(chain, *projected);
            if (!validation.accepted) {
                uint32_t end = layout.inputNext;
                while (end > engine::NodeGraphLayout::Output)
                    end = layout.next[size_t(layout.indexOf(chain, end))];
                // Incomplete wires are editable/savable. A complete but illegal
                // path is rejected atomically by the caller, never auto-sorted.
                if (end != engine::NodeGraphLayout::Input) return false;
                *projected = acceptedChain; incomplete = true;
            }
        } else validation = engine::validateChain(chain);
        if(!validation.accepted && !incomplete)return false;
        const auto previous = prior ? *prior : facade.pendingSettings();
        auto s = facade.pendingSettings();
        if (chain.mode == engine::ChainMode::Node && !incomplete) {
            draftGlobals.apply(s);
            // A detached singleton owns editable values, not live resources.
            if (!projected->firstOf(engine::EffectType::SuperResolution)) {
                s.srTarget = previous.srTarget; s.videoSrQuality = previous.videoSrQuality;
                s.dlssSrModel = previous.dlssSrModel;
                s.vsrStrength = previous.vsrStrength; s.nisSharpness = previous.nisSharpness;
                s.srPrescale = previous.srPrescale; s.srOutput = previous.srOutput;
                s.dualSrEnabled=previous.dualSrEnabled;s.dualSrTarget=previous.dualSrTarget;s.dualSrQuality=previous.dualSrQuality;
            }
            if (!projected->firstOf(engine::EffectType::FrameGeneration)){
                s.frameGenerationBackend = previous.frameGenerationBackend;
                s.vfgQuality = previous.vfgQuality;
            }
        }
        engine::fromChain(*projected, s);
        s.content=engine::currentContentRate(s.content);
        if(const auto error=s.validate();!error.empty()){
            framedoubler::log::error("qml-settings",error);
            validation={false,"效果参数无效，未提交；详见诊断日志"};return false;
        }
        const auto order = engine::runtimeOrder(*projected);
        const bool changed = s != previous || order != engine::runtimeOrder(acceptedChain);
        if (apply && changed) {
            if (const auto reason = unavailableEffects(s); !reason.isEmpty()) {
                validation = {false, "当前硬件或包不支持所选效果，请查看组件页"};
                framedoubler::log::warn("effect-availability", reason.toStdString());
                return false;
            }
        }
        if(apply && changed && !facade.applySettings(s,order)){
            facade.setPending(previous);
            validation={false,"引擎未接受设置，已保留原状态"};
            return false;
        }
        if(!apply || !changed)facade.setPending(s);
        acceptedChain = *projected;
        options = engine::PlayerOptions::from(s,order);
        return true;
    }

    // Last published snapshot and the revision it came from. Polling compares
    // revisions, so an unchanged snapshot costs one comparison per tick.

    // The chain the UI edits, kept in step with the facade's pending settings.
    uint64_t fgAutoSession = 0;
    engine::ContentRate fgAutoContent = engine::ContentRate::Transport;
};


uint32_t primaryGpuVendor();
const DXGI_ADAPTER_DESC1* engineAdapterDesc();
bool vfgHardwarePossible();
unsigned normalizeFgMultiplier(unsigned value, engine::FrameGenerationBackend backend, unsigned cap);
QString fgEffectId(engine::FrameGenerationBackend backend);

} // namespace framedoubler::ui
