// QML bridge: Preferences responsibilities.
#include "framedoubler/Brand.h"
#include "../QmlPlayerBridge_p.h"
#include "../GameSubController.h"
#include <QJsonDocument>
#include "framedoubler/pipeline/FdHudStill.h"
#include "framedoubler/pipeline/FdOverlay.h"
#include "framedoubler/engine/FdAmbient.h"
#include "framedoubler/engine/FdAudioMix.h"
#include "framedoubler/pipeline/FdEnhanceShape.h"
#include "framedoubler/sink/SoundProfile.h"
#include <QColor>
#include <QFontDatabase>
#include <QRegularExpression>
#include <QSysInfo>
#include <QWindow>
#include "framedoubler/engine/PerfReport.h"
#include "framedoubler/gfx/D3D12DeviceContext.h"

namespace framedoubler::ui {
namespace {
void updateHanFontFallback(const QString& language) {
    QStringList families;
    if (language == u"ja")
        families = {QStringLiteral("Yu Gothic UI"), QStringLiteral("Meiryo")};
    else if (language == u"zh-TW")
        families = {QStringLiteral("Microsoft JhengHei UI"), QStringLiteral("Microsoft JhengHei")};
    else if (language == u"zh-CN")
        families = {QStringLiteral("Microsoft YaHei UI"), QStringLiteral("Microsoft YaHei"), QStringLiteral("Noto Sans SC")};
    else if (language == u"ko")
        families = {QStringLiteral("Malgun Gothic")};
    if (QFontDatabase::applicationFallbackFontFamilies(QChar::Script_Han) != families) {
        QFontDatabase::setApplicationFallbackFontFamilies(QChar::Script_Han, families);
        // Qt 6.8 also keeps font engines attached to existing QFont values.
        QFont::cleanup();
    }
}

constexpr const char* shapeKeys[] = {"fdShapeShadows", "fdShapeMidtones", "fdShapeHighlights",
                                     "fdShapeHue", "fdShapeMaxBrighten", "fdShapeMaxDarken"};
constexpr const char* cropKeys[] = {"captureCropLeft", "captureCropTop", "captureCropRight", "captureCropBottom"};

std::array<float,5> eqValues(const QString& text) {
    std::array<float,5> values{};
    const auto fields = text.split(u',');
    if (fields.size() != qsizetype(values.size())) return values;
    for (qsizetype i=0;i<fields.size();++i) values[size_t(i)]=fields[i].toFloat();
    return values;
}
}

engine::PresetProOptions QmlPlayerBridge::captureProOptions(uint32_t contents) const {
    using engine::PresetContent;
    const auto& i = *impl_;
    const auto& s = i.facade.pendingSettings();
    engine::PresetProOptions p;
    if (contents & presetContentMask(PresetContent::Flow)) p.dedupMode = lastDedupMode();
    if (contents & presetContentMask(PresetContent::FrameGeneration)) {
        p.hudStill = i.prefBool("fdHudStill", false);
        p.crosshairHold = i.prefBool("fdCrosshairHold", false);
    }
    if (contents & presetContentMask(PresetContent::Chain)) {
        const auto web = [&](const char* key) {
            return i.prefs.contains(key) ? i.prefString(key) == u"web" : i.prefBool("nrWebEditor", false);
        };
        p.residualWeb = web("nrResidualView");
        p.correctionWeb = web("nrCorrectionView");
        p.exclusionOverlay = exclusionOverlayVisible();
        for (size_t n = 0; n < p.shape.size(); ++n) p.shape[n] = i.prefInt(shapeKeys[n], p.shape[n]);
        p.nrReuse = int(s.nrReuse);
        p.holdStrength = s.nrHoldStrength;
        p.holdTolerance = s.nrHoldTolerance;
    }
    if (contents & presetContentMask(PresetContent::Audio)) {
        p.volume = i.snapshot.volume;
        p.muted = i.snapshot.muted;
        p.monitor = i.prefBool("captureAudioMonitor", true);
        p.recordMic = recordingMicrophone();
        p.micMuted = i.prefBool("micMuted", false);
        p.micGainDb = i.prefInt("micGainDb", 0);
        p.soundPreset = i.prefInt("soundPreset", 0);
        p.eq = eqValues(i.prefString("soundEq"));
        p.audioTrack = selectedAudioTrack();
    }
    if (contents & presetContentMask(PresetContent::VideoOutput)) {
        p.aspect = i.aspectMode;
        p.compareMode = i.compareMode;
        p.compareBase = i.compareBase;
        p.compareSplit = float(i.compareSplit);
        p.holdCompare = i.prefBool("holdCompare", true);
        p.forceSdr = s.forceSdrPreview;
        p.ambientFill = i.prefBool("fdAmbientFill", false);
        p.crop = i.prefBool("captureCrop", false);
        for (size_t n = 0; n < p.cropEdges.size(); ++n) p.cropEdges[n] = i.prefInt(cropKeys[n], 0);
        p.hdrAxesMode = hdrPresetMode() == u"axes";
        p.hdrFromAxes = hdrAppliedFrom() == u"axes";
        const auto axes = hdrAxes();
        p.hdrContent = axes.value("content").toString().toStdString();
        p.hdrEnvironment = axes.value("environment").toString().toStdString();
        p.hdrTitleMemory = hdrTitleMemory();
        p.hdrAutoRecommend = hdrAutoRecommend();
        p.doviFollow = s.doviFollow;
        p.doviAverage = s.doviFollowAverage;
        p.doviP7 = s.doviP7Compose;
    }
    return p;
}

void QmlPlayerBridge::restoreProOptions(const engine::PresetEntry& entry) {
    if (!entry.pro) return;
    using engine::PresetContent;
    const auto& p = *entry.pro;
    auto& i = *impl_;
    auto& prefs = i.prefs;
    if (entry.contents & presetContentMask(PresetContent::Flow)) prefs["lastDedupMode"] = p.dedupMode;
    if (entry.contents & presetContentMask(PresetContent::FrameGeneration)) {
        prefs["fdHudStill"] = p.hudStill;
        prefs["fdCrosshairHold"] = p.crosshairHold;
        applyPreference(QStringLiteral("fdCrosshairHold"));
    }
    if (entry.contents & presetContentMask(PresetContent::Chain)) {
        prefs["nrResidualView"] = p.residualWeb ? "web" : "list";
        prefs["nrCorrectionView"] = p.correctionWeb ? "web" : "list";
        prefs["exclusionOverlay"] = p.exclusionOverlay;
        i.maskOverlayGeometry.clear();
        updateMaskOverlay();
        for (size_t n = 0; n < p.shape.size(); ++n) prefs[shapeKeys[n]] = p.shape[n];
        prefs["nrReuse"] = p.nrReuse;
        prefs["nrHoldStrength"] = p.holdStrength;
        prefs["nrHoldTolerance"] = p.holdTolerance;
        applyPreference(QStringLiteral("fdShapeShadows"));
    }
    if (entry.contents & presetContentMask(PresetContent::Audio)) {
        const bool micChanged = recordingMicrophone() != p.recordMic;
        const bool monitorChanged = i.prefBool("captureAudioMonitor", true) != p.monitor;
        prefs["volume"] = p.volume;
        prefs["audioMuted"] = p.muted;
        prefs["captureAudioMonitor"] = p.monitor;
        prefs["recordMic"] = p.recordMic;
        prefs["micMuted"] = p.micMuted;
        prefs["micGainDb"] = p.micGainDb;
        prefs["soundPreset"] = p.soundPreset;
        QStringList gains;
        for (float gain : p.eq) gains << QString::number(gain, 'g', std::numeric_limits<float>::max_digits10);
        prefs["soundEq"] = gains.join(u',');
        i.engine.setVolume(p.volume, p.muted);
        i.snapshot.volume = p.volume;
        i.snapshot.muted = p.muted;
        applyPreference(QStringLiteral("soundPreset"));
        applyPreference(QStringLiteral("micGainDb"));
        if (micChanged) applyPreference(QStringLiteral("recordMic"));
        if (monitorChanged) applyPreference(QStringLiteral("captureAudioMonitor"));
        if (p.audioTrack >= 0 && p.audioTrack != selectedAudioTrack() &&
            std::ranges::any_of(i.snapshot.audioTracks, [&](const auto& t) { return t.streamIndex == p.audioTrack; }))
            setSelectedAudioTrack(p.audioTrack);
        emit snapshotChanged();
    }
    if (entry.contents & presetContentMask(PresetContent::VideoOutput)) {
        const bool aspectChanged = i.aspectMode != p.aspect;
        i.aspectMode = p.aspect;
        i.compareMode = p.compareMode;
        i.compareBase = p.compareBase;
        i.compareSplit = p.compareSplit;
        prefs["aspect"] = p.aspect;
        prefs["holdCompare"] = p.holdCompare;
        prefs["captureForceSdr"] = p.forceSdr;
        prefs["fdAmbientFill"] = p.ambientFill;
        prefs["captureCrop"] = p.crop;
        for (size_t n = 0; n < p.cropEdges.size(); ++n) prefs[cropKeys[n]] = p.cropEdges[n];
        prefs["hdrPresetMode"] = p.hdrAxesMode ? "axes" : "legacy";
        prefs["hdrAppliedFrom"] = p.hdrFromAxes ? "axes" : "legacy";
        prefs["hdrAxesContent"] = QString::fromStdString(p.hdrContent);
        prefs["hdrAxesEnvironment"] = QString::fromStdString(p.hdrEnvironment);
        prefs["hdrTitleMemory"] = p.hdrTitleMemory;
        prefs["hdrAutoRecommend"] = p.hdrAutoRecommend;
        prefs["doviFollow"] = p.doviFollow;
        prefs["doviFollowAverage"] = p.doviAverage;
        prefs["doviP7Compose"] = p.doviP7;
        applyPreference(QStringLiteral("fdAmbientFill"));
        applyAspect(aspectChanged);
        if (!i.holdKeyDown) i.engine.comparison(p.compareMode, p.compareBase, p.compareSplit);
        emit compareChanged();
    }
    emit preferencesChanged();
}

double QmlPlayerBridge::soundResponseDb(int preset, const QVariantList& eq, double hz) const {
    sink::SoundProfileSettings settings;
    settings.preset=preset;
    for (size_t i=0;i<settings.customDb.size()&&i<size_t(eq.size());++i) settings.customDb[i]=eq[qsizetype(i)].toFloat();
    return sink::SoundProcessor::presetResponseDb(settings,hz);
}

// After the gain, mute and filters: what recordings and the replay receive.
QVariantMap QmlPlayerBridge::microphoneLevels() const {
    const auto levels=engine::fdMicMeter().take();
    const auto status=engine::microphoneStatus();
    return {{"peak",levels.peakDb},{"rms",levels.rmsDb},{"open",status.open},
            {"device",QString::fromStdWString(status.device)},
            {"error",status.open||status.error.empty()?QString():uiText(status.error)}};
}

// --- shell preferences -------------------------------------------------------
bool QmlPlayerBridge::reducedMotion() const { return impl_->facade.reducedMotion(); }
int QmlPlayerBridge::uiDeviceGeneration() const { return impl_->uiDeviceGeneration; }
void QmlPlayerBridge::noteUiDeviceRecreated(const QString& window) {
    ++impl_->uiDeviceGeneration;
    framedoubler::log::warn("ui-device", std::format("{} scene graph recreated after a lost graphics device; icons rebuilt generation={}",
                                              window.toStdString(), impl_->uiDeviceGeneration));
    emit uiDeviceGenerationChanged();
}
void QmlPlayerBridge::setReducedMotion(bool value) {
    if (impl_->facade.reducedMotion() == value) return;
    impl_->facade.setReducedMotion(value);
    emit settingsChanged();
}
QString QmlPlayerBridge::defaultPage() const { return utf8Of(impl_->facade.defaultPage()); }
void QmlPlayerBridge::setDefaultPage(const QString& value) {
    if (utf8Of(impl_->facade.defaultPage()) == value) return;
    impl_->facade.setDefaultPage(wideOf(value));
    emit settingsChanged();
}
QString QmlPlayerBridge::defaultPageLabel() const {
    const QString page = defaultPage();
    if (page == QLatin1String("min")) return tr("极简模式");
    if (page == QLatin1String("pro")) return tr("专业模式");
    if (page == QLatin1String("last")) return tr("上次");
    return tr("首页");
}

QString QmlPlayerBridge::initialPage() const {
    // The saved preference unless a test override was set; "last" reopens the
    // page the previous session ended on.
    if (!impl_->initialPageOverride.isEmpty()) return impl_->initialPageOverride;
    // Automatic resume starts capture, so open where the picture is shown.
    if (impl_->prefBool("autoResume", false)) return QStringLiteral("pro");
    if (defaultPage() == QLatin1String("last")) {
        const QString last = impl_->prefString("lastPage");
        return last.isEmpty() || last == QLatin1String("set") ? QStringLiteral("home") : last;
    }
    return defaultPage();
}
void QmlPlayerBridge::setInitialPage(const QString& value) {
    impl_->initialPageOverride = value;
    emit settingsChanged();
}

QString QmlPlayerBridge::currentPage() const { return impl_->currentPage; }
void QmlPlayerBridge::setCurrentPage(const QString& value) {
    impl_->currentPage = value;
    static const QStringList remembered{"home", "min", "pro", "node", "set", "exp"};
    if (remembered.contains(value) && impl_->prefString("lastPage") != value) {
        impl_->prefs["lastPage"] = value == QLatin1String("node") ? QStringLiteral("pro") : value;
        impl_->savePrefs();
    }
}

QVariantList QmlPlayerBridge::componentList() const {
    if (!impl_->componentListRead) { impl_->componentList = readComponentList(); impl_->componentListRead = true; }
    return impl_->componentList;
}
void QmlPlayerBridge::refreshComponentList() {
    auto list = readComponentList();
    impl_->componentListRead = true;
    if (list == impl_->componentList) return;
    impl_->componentList = std::move(list);
    emit componentListChanged();
}
QVariantList QmlPlayerBridge::readComponentList() const {
    // Read from the runtime manifest the build produces rather than a list written
    // by hand here, so the page cannot claim a component the package lacks.
    QVariantList out;
    // DirectML are not offered, so their rows are gone.
    const auto vfgDirectory=pipeline::VfgBackend::runtimeDirectory(runtime::localRuntimeDirectory().wstring());
    const bool vfgAvailable=pipeline::VfgBackend::runtimeAvailable(runtime::localRuntimeDirectory().wstring());
    out<<QVariantMap{{"name",QStringLiteral("NVIDIA VFG")},{"detail",QString::fromStdWString(vfgDirectory)},
        {"loaded",vfgAvailable},{"experimental",true}};
    const auto manifest = runtime::localRuntimeDirectory() / L"release-runtime-manifest.json";
    QFile file(QString::fromWCharArray(manifest.c_str()));
    if (!file.open(QIODevice::ReadOnly)) {
        // No manifest is a reportable fact, not a reason to invent entries.
        return out;
    }
    const auto document = QJsonDocument::fromJson(file.readAll());
    const auto entries = document.isArray() ? document.array()
                                            : document.object().value(QStringLiteral("files")).toArray();
    for (const auto& value : entries) {
        const auto object = value.toObject();
        QVariantMap item;
        item["name"] = object.value(QStringLiteral("name")).toString();
        // Release manifests write fileVersion/authenticode; keep the short keys too.
        auto field = [&](const char* primary, const char* fallback) {
            const QString text = object.value(QLatin1String(primary)).toString();
            return text.isEmpty() ? object.value(QLatin1String(fallback)).toString() : text;
        };
        const QString version = field("version", "fileVersion");
        const QString signature = field("signature", "authenticode");
        const bool experimental = object.value(QStringLiteral("experimental")).toBool();
        // Several runtimes share a file name (the NR slots); the folder tells them apart.
        const QString path = object.value(QStringLiteral("path")).toString();
        const QString folder = path.section(QLatin1Char('/'), 0, -2);
        QStringList detail;
        for (const QString& part : {version, signature, folder})
            if (!part.isEmpty()) detail << part;
        item["detail"] = detail.join(QStringLiteral(" · "));
        item["loaded"] = object.value(QStringLiteral("loaded")).toBool(true);
        item["experimental"] = experimental;
        if (!item["name"].toString().isEmpty()) out << item;
    }
    return out;
}

void QmlPlayerBridge::openProjectPage() {
    // 关于 → 交流群: the group QR codes are kept current in the project README.
    if (!QDesktopServices::openUrl(QUrl(QString::fromLatin1(brand::kReadmeUrl))))
        emit notice(tr("无法打开浏览器"), true);
}

void QmlPlayerBridge::copyDiagnostics() {
    if (auto* clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(diagnosticsReport());
        emit notice(tr("诊断信息已复制"), false);
    }
}

void QmlPlayerBridge::openLink(const QString& key) {
    QUrl url;
    if (key == u"homepage") url = QUrl(QString::fromLatin1(brand::kHomepageUrl));
    else if (key == u"source") url = QUrl(QString::fromLatin1(brand::kRepositoryUrl));
    else if (key == u"veyra") url = QUrl(QString::fromLatin1(brand::kUpstreamUrl));
    else if (key == u"pushfps") url = QUrl(QString::fromLatin1(brand::kPushFpsUrl));
    else if (key == u"discord") url = QUrl(QString::fromLatin1(brand::kDiscordInviteUrl));
    else if (key == u"release") url = QUrl(QString::fromLatin1(brand::kReleasesUrl) + QStringLiteral("/tag/v") + version());
    else if (key == u"license") {
        const QString local = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("licenses/LICENSE"));
        url = QFileInfo::exists(local) ? QUrl::fromLocalFile(local) : QUrl(QString::fromLatin1(brand::kLicenseUrl));
    }
    if (!url.isValid() || url.isEmpty()) return;
    framedoubler::log::info("ui-link", std::format("open key={} url={}", key.toStdString(), url.toString().toStdString()));
    if (qEnvironmentVariableIsSet("FRAMEDOUBLER_TEST_NO_BROWSER")) return;
    if (!QDesktopServices::openUrl(url)) emit notice(tr("无法打开浏览器"), true);
}

// The z-order only: Qt's WindowStaysOnTopHint can recreate the native window,
// which the video child window cannot follow (PushFPS).
bool QmlPlayerBridge::setAlwaysOnTop(QObject* window, bool onTop) {
    auto* w = qobject_cast<QWindow*>(window);
    if (!w) return false;
    const auto hwnd = reinterpret_cast<HWND>(w->winId());
    if (!hwnd) return false;
    const BOOL ok = SetWindowPos(hwnd, onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    if (!ok) framedoubler::log::warn("ui-window", std::format("always on top failed error={}", GetLastError()));
    return ok != FALSE;
}

QString QmlPlayerBridge::performanceReport() const {
    const auto& s = impl_->snapshot;
    const auto& flow = s.metrics.flow;
    engine::perfreport::Facts f;
    f.version = version().toStdString();
    f.windows = QSysInfo::kernelVersion().toStdString();
    f.runtime = runtimeInstall().value(QStringLiteral("version")).toString().toStdString();
    if (const auto* adapter = engineAdapterDesc()) {
        f.gpu = QString::fromWCharArray(adapter->Description).toStdString();
        f.gpuMemoryMb = uint64_t(adapter->DedicatedVideoMemory) >> 20;
        if (adapter->VendorId == 0x10DE) f.driver = QString::fromStdWString(gfx::nvidiaDriverVersion()).toStdString();
    }
    f.displayHz = impl_->displayRefreshHz;
    f.vrrState = vrrState();
    f.playing = s.running && !s.image && hasSource();
    f.capture = s.capture;
    f.sourceWidth = s.sourceWidth; f.sourceHeight = s.sourceHeight;
    f.sourceFps = s.nominalSourceFps;
    f.hdr = s.sourceHdr;
    if (s.capture) { f.captureFps = s.captureFps; f.captureReceived = s.captureReceived; f.captureDropped = s.captureDropped; }
    f.contentFps = s.contentFps;
    f.fgOn = fgEnabled();
    if (f.fgOn) {
        f.fgMethod = fgBackendName().toStdString();
        static constexpr const char* qualities[] = {"low", "medium", "high", "high-medium", "high-low", "medium-low"};
        const int q = vfgQuality();
        if (f.fgMethod == "vfg" && q >= 0 && q < 6) f.fgQuality = qualities[q];
        f.multiplier = uint32_t(std::max(1, fgMultiplier()));
        f.multiplierNow = s.previewFgMultiplier;
    }
    f.duplicateRemoval = contentRate();
    const int cap = outputRateMode();
    f.outputCap = cap == 0 ? "off" : cap == 1 ? "display" : std::to_string(int(std::lround(outputCustomFps())));
    f.nr = nrAnyEnabled(); f.sr = srEnabled(); f.videoHdr = videoHdr();
    f.ratesReady = flow.rateWindowReady;
    f.fgActive = s.fgActive; f.budgetLimited = s.fgBudgetLimited;
    f.capSkipping = s.captureFgCapped; f.staticPreview = s.captureStaticPreview;
    f.realFps = flow.realPresentFps; f.generatedFps = flow.generatedPresentFps;
    f.presentedFps = s.submissionFps; f.low1Fps = s.submissionLow1Fps;
    f.latencyMs = flow.softwareLatencyMs; f.latencyP95Ms = flow.softwareLatencyP95Ms; f.latencySamples = flow.latencySamples;
    if (gpuUtilizationKnown()) f.gpuPercent = gpuUtilization();
    return QString::fromStdString(engine::perfreport::json(f));
}

bool QmlPlayerBridge::copyPerformanceReport() {
    auto* clipboard = QGuiApplication::clipboard();
    if (!clipboard) { emit notice(tr("无法复制到剪贴板"), true); return false; }
    const QString report = performanceReport();
    clipboard->setText(report);
    const bool playing = impl_->snapshot.running && !impl_->snapshot.image && hasSource();
    framedoubler::log::info("perf-report", std::format("copied playing={} bytes={}", playing, report.size()));
    emit notice(playing ? tr("성능 보고서를 복사했습니다. 개인 정보 없이 문제 신고에 붙여 넣을 수 있습니다.")
                        : tr("성능 보고서를 복사했습니다. 지금은 화면이 없어 그래픽 카드와 설정만 들어 있습니다."), false);
    return true;
}


// --- shell preferences (P4-f / P4-c / P4-d) --------------------------------
QVariantMap QmlPlayerBridge::preferences() const { return impl_->prefs; }
QString QmlPlayerBridge::gpuPriorityStatus() const {
    const auto status=gfx::gpuPriorityStatus();
    const auto name=[](int priority){return priority==5?tr("实时"):priority==4?tr("高"):tr("普通");};
    if(status.state==gfx::GpuPriorityState::Pending)return tr("创建显卡会话后生效");
    if(status.state==gfx::GpuPriorityState::Unavailable)return tr("系统不支持调整 GPU 优先级");
    if(status.state==gfx::GpuPriorityState::Rejected)return tr("系统未接受设置，当前：%1").arg(status.actual<0?tr("未知"):name(status.actual));
    if(status.capped)return tr("已生效：%1（抖音直播伴侣运行中，暂不使用实时）").arg(name(status.actual));
    return tr("已生效：%1").arg(name(status.actual));
}
bool QmlPlayerBridge::enhancementPrewarmAvailable() const {
    // PreviewGpuSession::prepare refuses RTX 30/40 (patched FG sessions keep the
    // full NGX lifetime), so the switch must not look usable there either.
    const auto gpu=effectGpu();
    return gpu.vendor==0x10DE&&!ngx::FgCompatibilitySession::requested(gpu.vendor,gpu.deviceId);
}
void QmlPlayerBridge::scheduleEnhancementPrewarm(){
    QTimer::singleShot(2000,this,[this]{
        if(!impl_->prefBool("prewarmEnhancement",false)||!enhancementPrewarmAvailable()||impl_->openingSource||impl_->snapshot.running||!impl_->engine.idle())return;
        if(engine::runtimeOrder(impl_->activeRuntime()))return;
        const auto saved=impl_->prefs.value(QStringLiteral("lastSourceExtent")).toMap();
        const auto width=saved.value("width",1920).toUInt(),height=saved.value("height",1080).toUInt();
        const bool valid=width>=64&&height>=64&&width<=3840&&height<=2160;
        impl_->engine.prewarmEnhancement(impl_->facade.pendingSettings(),valid?width:1920,valid?height:1080);
    });
}
void QmlPlayerBridge::rememberWindowSize(int width, int height) {
    // Only kept when the user chose "记住上次"; the key is internal.
    if (width < 400 || height < 200 || width > 16384 || height > 16384) return;
    const QString v = QStringLiteral("%1x%2").arg(width).arg(height);
    if (impl_->prefs.value(QStringLiteral("lastWindow")).toString() == v) return;
    impl_->prefs[QStringLiteral("lastWindow")] = v;
    if (!impl_->savePrefs()) framedoubler::log::warn("ui-prefs", "last window size not saved");
}
namespace {
QString displayInterfaceId(const QScreen* screen, QString* description = nullptr) {
    if (!screen || QGuiApplication::platformName() != QLatin1String("windows")) return {};
    // Qt keeps screen origins in native pixels on Windows.
    const auto origin = screen->geometry().topLeft();
    const auto monitor = MonitorFromPoint(POINT{origin.x(), origin.y()}, MONITOR_DEFAULTTONULL);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO*>(&info)) ||
        info.rcMonitor.left != origin.x() || info.rcMonitor.top != origin.y()) return {};
    QString id;
    for (DWORD index = 0; ; ++index) {
        DISPLAY_DEVICEW device{};
        device.cb = sizeof(device);
        if (!EnumDisplayDevicesW(info.szDevice, index, &device, EDD_GET_DEVICE_INTERFACE_NAME)) break;
        if (!(device.StateFlags & DISPLAY_DEVICE_ACTIVE) || !device.DeviceID[0]) continue;
        const auto candidate = QString::fromWCharArray(device.DeviceID).toCaseFolded();
        // Mirrored outputs share one rectangle, so there is no single target to save.
        if (!id.isEmpty() && id != candidate) return {};
        id = candidate;
        if (description) *description = QString::fromWCharArray(device.DeviceString).trimmed();
    }
    return id;
}

QScreen* findFullscreenDisplay(const QString& id) {
    if (id.isEmpty()) return nullptr;
    for (auto* screen : QGuiApplication::screens()) {
        if (displayInterfaceId(screen) == id) return screen;
    }
    return nullptr;
}
}

QRect QmlPlayerBridge::screenAvailableAt(int x, int y) const {
    QScreen* screen = QGuiApplication::screenAt(QPoint(x, y));
    if (!screen) screen = QGuiApplication::primaryScreen();
    return screen ? screen->availableGeometry() : QRect(0, 0, 1920, 1040);
}
QRect QmlPlayerBridge::launchScreenAvailable() const {
    const QPoint at = QCursor::pos();
    return screenAvailableAt(at.x(), at.y());
}

QVariantList QmlPlayerBridge::fullscreenDisplays() const {
    struct Entry { QString id, name; const QScreen* screen; };
    std::vector<Entry> entries;
    for (const auto* screen : QGuiApplication::screens()) {
        QString description;
        const auto id = displayInterfaceId(screen, &description);
        if (id.isEmpty()) continue;
        auto name = screen->name();
        if ((name.isEmpty() || name.startsWith(QStringLiteral("\\\\.\\"))) && !description.isEmpty()) name = description;
        entries.push_back({id, name, screen});
    }
    QVariantList displays;
    for (const auto& entry : entries) {
        const auto bounds = entry.screen->geometry();
        const auto size = bounds.size() * entry.screen->devicePixelRatio();
        auto label = QStringLiteral("%1 · %2×%3 · %4 Hz").arg(entry.name).arg(size.width()).arg(size.height())
                         .arg(qRound(entry.screen->refreshRate()));
        // Two monitors of one model: the position tells them apart.
        if (std::count_if(entries.begin(), entries.end(), [&](const Entry& other) { return other.name == entry.name; }) > 1)
            label += QStringLiteral(" · (%1, %2)").arg(bounds.x()).arg(bounds.y());
        displays.append(QVariantMap{{"id", entry.id}, {"label", std::move(label)}});
    }
    return displays;
}

QString QmlPlayerBridge::fullscreenDisplayId(QObject* object) const {
    const auto* window = qobject_cast<QWindow*>(object);
    return window ? displayInterfaceId(window->screen()) : QString{};
}

bool QmlPlayerBridge::placeFullscreenWindow(QObject* object, const QString& display, const QRect& restoreGeometry) const {
    auto* window = qobject_cast<QWindow*>(object);
    if (!window || window->visibility() == QWindow::FullScreen) return false;
    const bool restoring = restoreGeometry.isValid();
    auto* target = findFullscreenDisplay(display);
    auto* current = window->screen();
    if (!QGuiApplication::screens().contains(current)) current = nullptr;
    if (!target && restoring) target = QGuiApplication::screenAt(restoreGeometry.center());
    if (!target && restoring) target = current ? current : QGuiApplication::primaryScreen();
    if (!target) return false;

    if (current != target) {
        // Another virtual desktop would recreate the native window and drop the video child.
        if (current && !current->virtualSiblings().contains(target)) return false;
        window->setScreen(target);
    }
    if (restoring) {
        const auto area = target->availableGeometry();
        const int width = std::min(restoreGeometry.width(), area.width());
        const int height = std::min(restoreGeometry.height(), area.height());
        const int x = std::clamp(restoreGeometry.x(), area.x(), area.x() + area.width() - width);
        const int y = std::clamp(restoreGeometry.y(), area.y(), area.y() + area.height() - height);
        window->setGeometry(x, y, width, height);
    } else {
        window->setPosition(target->geometry().topLeft());
    }
    return true;
}

bool QmlPlayerBridge::setPreference(const QString& key, const QVariant& value) {
    if(key==QLatin1String("blackmagicNativeCapture")){
        if(captureQueryBusy()){emit notice(tr("请等待采集设备查询完成后再切换接口"),true);return false;}
        if(captureBlackmagicDevice())impl_->prefs[source::decklink::isPath(impl_->captureDevice)?"blackmagicNativeLastDevice":"blackmagicDirectShowLastDevice"]=utf8Of(impl_->captureDevice);
    }
    static const QHash<QString, std::pair<int, int>> ranges{
        {"subtitleSize", {16, 56}}, {"subtitleFont", {0, 5}}, {"subtitleOutline", {0, 3}},
        {"subtitleMargin", {0, 240}}, {"subtitleLines", {0, 8}},
        {"liveSubtitleSize", {0, 56}}, {"liveSubtitleShadow", {-1, 8}}, {"liveSubtitleLines", {0, 3}},
        {"gameSubPoliceSize", {-1, Impl::maxGameSubSize}}, {"gameSubRadioSize", {-1, Impl::maxGameSubSize}},
        {"gameSubMusicSize", {-1, Impl::maxGameSubSize}}, {"gameSubNpcSize", {-1, Impl::maxGameSubSize}},
        {"gameSubSize", {0, Impl::maxGameSubSize}}, {"captionBackgroundOpacity", {0, 100}},
        {"captionBottomSpace", {-8, 15}},
        {"gameSubOffset", {-5000, 5000}}, {"gameSpeechModel", {0, 1}},
        // 列表模式 parameter panel width (ProPage splitter); QML clamps it to the window.
        {"listInspectorWidth", {440, 4000}},
        // Network sources (#48): seconds to collect before the first picture; -1 follows the buffer level.
        {"networkPrebuffer", {-1, 60}},
        {"networkTimeshift", {0, 600}},
        // Live recording: the target bitrate for the file, and the frame rate
        // cap (0 keeps the presented rate).
        {"recordBitrateMbps", {0, 400}},
        {"recordFps", {0, 240}},
        {"virtualCameraFps", {0, 120}},
        {"fdGameFps", {30, 60}},
        {"recordSplitSeconds", {0, 86400}},
        {"recordSplitMiB", {0, 1048576}},
        // 0 off, 1 quarter-resolution first pass, 2 full.
        {"recordMultipass", {0, 2}},
        {"fullscreenFrameStatsCorner", {0, 3}},
        // Instant replay (#103): seconds the buffer keeps.
        {"replaySeconds", {15, 600}},
        {"fdLatencySize", {0, 2}}, {"fdLatencyX", {0, 1000}}, {"fdLatencyY", {0, 1000}},
        {"captureCropLeft", {0, 450}}, {"captureCropTop", {0, 450}}, {"captureCropRight", {0, 450}}, {"captureCropBottom", {0, 450}},
        {"soundPreset", {0, 6}}, {"micGainDb", {-60, 20}}, {"micGateDb", {-80, -10}},
        {"fdShapeShadows", {0, 200}}, {"fdShapeMidtones", {0, 200}}, {"fdShapeHighlights", {0, 200}},
        {"fdShapeHue", {0, 200}}, {"fdShapeMaxBrighten", {0, 100}}, {"fdShapeMaxDarken", {0, 100}}};
    static const QStringList flags{"recordHevc", "recordCfr", "recordAudio", "recordMic", "recordMicTrack", "replayEnabled", "subtitleEnabled", "subtitleBackground", "subtitleFit",
                                   "subtitleSecondLanguage", "audioForceStereo", "captureAudioMonitor", "captureHdmiPassthrough", "holdCompare",
                                   "magewellLowLatency", "blackmagicNativeCapture", "captureShowAllFrameRates", "cinePillHidden", "exportStopsPlayback", "obsGameCapture", "autoResume", "fullscreenMemoryProtection", "autoWindowsHdr", "prewarmEnhancement", "hdrFgCompatibility", "computeOnMonitorGpu", "deinterlace", "networkAutoReconnect",
                                   // 设置 → 外观 → 启动动画 / 启动音乐 / 剔除遮罩（2.1.9）
                                   "introAnimation", "introMusic", "exclusionOverlay", "fullscreenFrameStats",
                                   "fdHudStill", "fdCrosshairHold", "fdLatencyOverlay", "fdAutoFullscreen",
                                   "recordAsk", "recordVertical", "recordVerticalFill", "recordVerticalCopy", "captureCrop", "fdAmbientFill",
                                   "micHighPass", "micEqOn", "micGate", "micCompressor", "micMuted",
                                   "fdSmoothPacing", "fdGsyncChecked", "fdFineTuneOpen", "minimizeToTray",
                                   "runtimeUpdatePending", "alwaysOnTop", "screenshotPair", "exportPausesForPlay", "gameSubNpcCompletion",
                                   "gameSubEnabled", "gameSubShowPolice", "gameSubShowRadio", "gameSubShowNpc", "gameSubShowMusic",
                                   "captureSubtitles"};
    QVariant stored;
    const bool christmasChoice = key == u"palette" && seasonalPalette_ == u"xmas";
    if (ranges.contains(key)) {
        bool ok = false; const int n = value.toInt(&ok);
        const auto [low, high] = ranges.value(key);
        if (!ok || n < low || n > high) return false;
        if (key == u"virtualCameraFps" && n != 0 && n != 30 && n != 60 && n != 120) return false;
        if (key == QLatin1String("liveSubtitleSize") && n != 0 && n < 16) return false;
        stored = n;
    } else if (flags.contains(key)) {
        stored = value.toBool();
    } else if (key == QLatin1String("liveSubtitleColor")) {
        const auto valueText = value.toString().trimmed();
        const auto color = QColor::fromString(valueText);
        if (!color.isValid() || valueText.size() != 7 || !valueText.startsWith(u'#')) return false;
        stored = color.name(QColor::HexRgb);
    } else if (key == u"captionFont") {
        const auto id = value.toString();
        if (!captionFonts().contains(id)) return false;
        stored = id;
    } else if (key == u"gameSubPoliceDisplay" || key == u"gameSubRadioDisplay" ||
               key == u"gameSubMusicDisplay" || key == u"gameSubNpcDisplay" || key == u"gameSpeechDisplay") {
        const QString mode = value.toString();
        const bool bilingual = mode == u"both" && key == u"gameSpeechDisplay";
        if (mode != u"translated" && mode != u"original" && !bilingual) return false;
        stored = mode;
    } else if (key == u"gameSubPoliceZone" || key == u"gameSubRadioZone" ||
               key == u"gameSubNpcZone" || key == u"gameSubMusicZone") {
        const QString zone = value.toString();
        static const QStringList zones{"upperLeft", "upperCenter", "upperRight", "middleLeft",
                                       "middleRight", "bottomLeft", "bottomCenter", "bottomRight"};
        if (!zones.contains(zone)) return false;
        stored = zone;
    } else if (key == u"gameSubPosition" || key == u"gameSubGroupedPosition" || key == u"gameSpeechPosition") {
        const QString mode = value.toString();
        if (mode != u"top" && mode != u"middle" && mode != u"bottom") return false;
        stored = mode;
    } else if (key == u"gameSubLayout" || key == u"gameSubStyle") {
        const QString mode = value.toString();
        const QStringList options = key == u"gameSubLayout" ? QStringList{"channels", "center"}
                                                            : QStringList{"background", "outline", "shadow"};
        if (!options.contains(mode)) return false;
        stored = mode;
    } else if (key == QLatin1String("nrResidualView") || key == QLatin1String("nrCorrectionView")) {
        const auto view = value.toString();
        if (view != QLatin1String("web") && view != QLatin1String("list")) return false;
        stored = view;
    } else if (key == QLatin1String("screenshotFormat")) {
        const QString format = value.toString();
        if (format != QLatin1String("png") && format != QLatin1String("jpg") && format != QLatin1String("webp")) return false;
        stored = format;
    } else if (key == QLatin1String("screenshotDir")) {
        const QString dir = value.toString();
        if (!dir.isEmpty() && !QFileInfo(dir).isDir()) { emit notice(tr("截图目录不存在：%1").arg(dir), true); return false; }
        stored = dir;
    } else if (key == QLatin1String("recordDir")) {
        const QString dir = value.toString();
        if (!dir.isEmpty() && !QFileInfo(dir).isDir()) { emit notice(tr("录制目录不存在：%1").arg(dir), true); return false; }
        stored = dir;
    } else if (key == u"recordOutputHeight") {
        bool ok = false;
        const int height = value.toInt(&ok);
        if (!ok || (height != 0 && height != 720 && height != 1080 && height != 1440 && height != 1920 && height != 2160)) return false;
        stored = height;
    } else if (key == u"soundEq" || key == u"micEq") {
        const QStringList fields=value.toString().split(u',');
        if(fields.size()!=5)return false;
        for(const auto& field:fields){
            bool ok=false;
            const float gain=field.toFloat(&ok);
            if(!ok||!std::isfinite(gain)||gain < -12 || gain > 12)return false;
        }
        stored=fields.join(u',');
    } else if (key == QLatin1String("audioDevice")) {
        stored = value.toString();
    } else if (key == QLatin1String("recordMicDevice")) {
        // A recording endpoint id (empty: the default recording device).
        const QString id = value.toString();
        if (id.size() > 512) return false;
        stored = id;
    } else if (key == QLatin1String("sliderKeyStep")) {
        // Arrow-key step of a focused slider (设置 → 通用): 1, 0.1 or 0.01.
        bool ok = false; const double v = value.toDouble(&ok);
        if (!ok || !(qFuzzyCompare(v, 1.0) || qFuzzyCompare(v, 0.1) || qFuzzyCompare(v, 0.01))) return false;
        stored = v;
    } else if (key == QLatin1String("palette")) {
        const QString v = value.toString();
        static const QStringList palettes{"sunset", "dusk", "alien", "classic", "blossom", "ruby", "mocha", "nebula", "midnight"};
        if (!palettes.contains(v) && (v.isEmpty() || v != seasonalPalette_)) return false;
        stored = v;
    } else if (key == QLatin1String("accent")) {
        const QString v = value.toString();
        static const QStringList accents{"orange", "white", "pink", "red", "brown", "purple", "blue"};
        if (!accents.contains(v)) return false;
        stored = v;
    } else if (key == QLatin1String("runtimeSource")) {
        const QString v = value.toString();
        if (v != QLatin1String("veyra") && v != QLatin1String("framedoubler")) return false;
        stored = v;
    } else if (key == QLatin1String("gameSubSource")) {
        const QString v = value.toString();
        if (v != QLatin1String("github") && v != QLatin1String("drive")) return false;
        stored = v;
    } else if (key == QLatin1String("backdrop")) {
        bool ok = false; const int n = value.toInt(&ok);
        if (!ok || n < 0 || n > 2) return false;
        stored = n;
    } else if (key == QLatin1String("uiScale")) {
        bool ok = false; const int n = value.toInt(&ok);
        if (!ok || (n != 0 && n != 100 && n != 125 && n != 150)) return false;
        stored = n;
    } else if (key == QLatin1String("overlayCompat")) {
        // 设置 → 监控软件兼容; read by main.cpp before Qt starts.
        const QString v = value.toString();
        if (v != QLatin1String("auto") && v != QLatin1String("off")) return false;
        stored = v;
    } else if (key == QLatin1String("uiRenderer")) {
        // 设置 → 界面绘制 (framedoubler/ui/InterfaceRenderer.h); read by main.cpp before Qt starts.
        const QString v = value.toString();
        if (v != QLatin1String("software") && v != QLatin1String("gpu")) return false;
        stored = v;
    } else if (key == QLatin1String("gpuPriority")) {
        const QString v=value.toString();
        if(v!=QLatin1String("normal")&&v!=QLatin1String("high")&&v!=QLatin1String("realtime"))return false;
        stored=v;
    } else if (key == QLatin1String("decode")) {
        const QString v = value.toString();
        if (v != QLatin1String("auto") && v != QLatin1String("software") && v != QLatin1String("hardware")) return false;
        stored = v;
    } else if (key == QLatin1String("networkBuffer")) {
        // Network buffer level (#48): the ids of media::NetworkBufferLevel.
        const QString v = value.toString();
        static const QStringList levels{"auto", "off", "small", "medium", "large"};
        if (!levels.contains(v)) return false;
        stored = v;
    } else if (key == QLatin1String("networkCorrupt")) {
        // What to do with pictures damaged by packet loss (network sources only).
        const QString v = value.toString();
        if (v != QLatin1String("conceal") && v != QLatin1String("keyframe")) return false;
        stored = v;
    } else if (key == QLatin1String("captureDockMode")) {
        const QString mode = value.toString();
        if (mode != u"monitor" && mode != u"minimal") return false;
        stored = mode;
    } else if (key == QLatin1String("captureDockTransparency")) {
        bool ok = false;
        const int transparency = value.toInt(&ok);
        if (!ok || transparency < 0 || transparency > 55) return false;
        stored = transparency;
    } else if (key == QLatin1String("rememberPosition") || key == QLatin1String("dockPinned")) {
        stored = value.toBool();
    } else if (key == QLatin1String("updateSkippedVersion") || key == QLatin1String("lastRunVersion")) {
        const QString v = value.toString();
        const auto parts = v.split(QLatin1Char('.'));
        const bool version = parts.size() == 3 && std::all_of(parts.begin(), parts.end(), [](const QString& p) {
            bool ok = false; p.toUInt(&ok); return ok && !p.isEmpty() && p.size() <= 5;
        });
        if (!v.isEmpty() && !version) return false;
        stored = v;
    } else if (key == QLatin1String("language")) {
        const QString v = value.toString();
        static const QStringList languages{"auto", "zh-CN", "zh-TW", "en", "ja", "ko", "nl", "de", "es", "fr", "it", "pt-BR", "tr", "ar", "pl", "ru"};  // FrameDoubler: FrameDoubler + PushFPS
        if (!languages.contains(v)) return false;
        stored = v;
    } else if (key == QLatin1String("monitorGpu")) {
        const QString v = value.toString();
        if (!v.isEmpty() && std::none_of(impl_->gpuAdapters.begin(), impl_->gpuAdapters.end(), [&](const auto& a) { return a.id == v; })) return false;
        stored = v;
    } else if (key == QLatin1String("fdConsole")) {
        // FrameDoubler (from PushFPS): which console a game preset is for.
        const QString v = value.toString();
        static const QStringList consoles{"ps5", "ps5pro", "xbox", "switch", "switch2", "other"};
        if (!consoles.contains(v)) return false;
        stored = v;
    } else if (key == QLatin1String("fdProfiles")) {
        const QString v = value.toString();
        if (v.size() > 65536) return false;
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(v.toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !doc.isObject()) return false;
        stored = v;
    } else if (key == QLatin1String("fdQuickFolded")) {
        static const QStringList sections{"setup", "fg", "picture", "hud", "latency", "start"};
        QStringList kept;
        for (const auto& part : value.toString().split(QLatin1Char(','), Qt::SkipEmptyParts))
            if (sections.contains(part) && !kept.contains(part)) kept << part;
        stored = kept.join(QLatin1Char(','));
    } else if (key == QLatin1String("proFavorites")) {
        // Starred cards and rows of the pro panel, as "tab.item" keys in star order.
        static const QRegularExpression pattern(QStringLiteral("^[a-z]+\\.[a-z0-9-]{1,40}$"));
        QStringList kept;
        for (const auto& part : value.toString().split(QLatin1Char(','), Qt::SkipEmptyParts))
            if (pattern.match(part).hasMatch() && !kept.contains(part) && kept.size() < 128) kept << part;
        stored = kept.join(QLatin1Char(','));
    } else if (key == QLatin1String("fdOptimizeGoal")) {
        const QString goal = value.toString();
        if (goal != u"balanced" && goal != u"latency" && goal != u"smooth" && goal != u"picture") return false;
        stored = goal;
    } else if (key == u"fdOptimizeRestore" || key == u"fdOptimizeSkip" || key == u"fdLowestLatency" || key == u"fdSignalAdviceUndo") {
        const QString json = value.toString();
        if (json.size() > 4096) return false;
        const auto valueDoc = QJsonDocument::fromJson(json.toUtf8());
        const bool cleared = key == u"fdSignalAdviceUndo" && json.isEmpty();
        if (!cleared && (key == u"fdOptimizeSkip" ? !valueDoc.isArray() : !valueDoc.isObject())) return false;
        stored = json;
    } else if (key == QLatin1String("fdGamePresets")) {
        // FrameDoubler (from PushFPS): the user's own game presets, JSON written by the interface, size-capped and parsed.
        const QString v = value.toString();
        if (v.size() > 131072) return false;
        QJsonParseError error{};
        const QJsonDocument doc = QJsonDocument::fromJson(v.toUtf8(), &error);
        if (error.error != QJsonParseError::NoError || !(doc.isObject() || doc.isArray())) return false;
        stored = v;
    } else if (key == QLatin1String("fullscreenDisplay")) {
        const auto id = value.toString().trimmed().toCaseFolded();
        if (!id.isEmpty() && !findFullscreenDisplay(id)) return false;
        stored = id;
    } else if (key == QLatin1String("windowSize")) {
        const QString v = value.toString();
        static const QStringList sizes{"1280x800", "1440x933", "1600x1000", "1920x1200", "last"};
        if (!sizes.contains(v)) return false;
        stored = v;
    } else {
        return false;
    }
    if (impl_->prefs.value(key) == stored && !christmasChoice) return true;
    if (key == u"fdSignalAdviceUndo") {
        impl_->prefs[key] = stored;
        emit preferencesChanged();
        return true;
    }
    const auto previous = impl_->prefs;
    // X-Mas temporarily covers the last regular palette without replacing it.
    if (christmasChoice) impl_->prefs[QStringLiteral("xmas2026")] = stored.toString() == u"xmas";
    if (!christmasChoice || stored.toString() != u"xmas") impl_->prefs[key] = stored;
    if (!impl_->savePrefs()) {
        impl_->prefs = previous;
        emit notice(tr("偏好保存失败，已保留原设置"), true);
        return false;
    }
    framedoubler::log::info("ui-prefs", std::format("{}={}", key.toStdString(), stored.toString().toStdString()));
    applyPreference(key);
    if (key == u"captureSubtitles") impl_->engine.setCaptureSubtitles(stored.toBool());
    if (key == u"virtualCameraFps" && impl_->virtualCameraState.value("active").toBool()) setVirtualCameraEnabled(true);
    emit preferencesChanged();
    return true;
}
void QmlPlayerBridge::applyPreference(const QString& key) {
    if (key == u"gameSubEnabled") {
        if (gameSub_) static_cast<GameSubController*>(gameSub_)->setEnabled(impl_->prefs.value(key).toBool());
        return;
    }
    if (key == u"soundPreset" || key == u"soundEq") {
        sink::SoundProfileSettings sound;
        sound.preset=impl_->prefInt("soundPreset",0);
        sound.customDb=eqValues(impl_->prefString("soundEq"));
        sink::setSoundProfile(sound);
        return;
    }
    if (key.startsWith(u"mic")) {
        engine::FdMixSettings mix;
        mix.micDb=float(impl_->prefInt("micGainDb",0));
        mix.micMuted=impl_->prefBool("micMuted",false);
        mix.micHighPass=impl_->prefBool("micHighPass",false);
        mix.micEq=impl_->prefBool("micEqOn",false);
        mix.micEqDb=eqValues(impl_->prefString("micEq"));
        mix.micGate=impl_->prefBool("micGate",false);
        mix.micGateDb=float(impl_->prefInt("micGateDb",-45));
        mix.micCompressor=impl_->prefBool("micCompressor",false);
        engine::setPushMix(mix);
        return;
    }
    if (key.startsWith(u"fdShape")) {
        pipeline::setPushEnhanceShape({
            impl_->prefInt("fdShapeShadows",100),impl_->prefInt("fdShapeMidtones",100),
            impl_->prefInt("fdShapeHighlights",100),impl_->prefInt("fdShapeHue",100),
            impl_->prefInt("fdShapeMaxBrighten",0),impl_->prefInt("fdShapeMaxDarken",0)
        });
        return;
    }
    if (key == u"fdAmbientFill") {
        engine::setPushAmbientFill(impl_->prefBool("fdAmbientFill", false));
        return;
    }
    if (key.startsWith(u"captureCrop")) {
        applyAspect(false);
        return;
    }
    if (key == u"fdCrosshairHold" || key == u"fdHudStill") {
        const bool hold = impl_->prefBool("fdCrosshairHold", false);
        const bool still = impl_->prefBool("fdHudStill", false);
        const bool changed = pipeline::overlay::wanted() != hold || pipeline::hudstill::wanted() != still;
        pipeline::overlay::setWanted(hold);
        pipeline::hudstill::setWanted(still);
        if (changed && impl_->snapshot.running && settings().multiplier > 1) impl_->engine.refreshGraph();
        return;
    }
    if (key == "audioDevice") sink::setPreferredRenderEndpoint(impl_->prefString("audioDevice").toStdWString());
    if (key == "audioForceStereo" || key == "audioDevice" || key == "captureAudioMonitor" || key == "captureHdmiPassthrough") {
        const bool downmix = impl_->prefBool("audioForceStereo", false);
        sink::setForceStereoDownmix(downmix);
        impl_->engine.hdmiBitstream().configure({
            impl_->prefBool("captureHdmiPassthrough", false) && !downmix && impl_->prefBool("captureAudioMonitor", true),
            impl_->prefString("audioDevice").toStdWString()});
        emit audioDevicesChanged();
    }
    if(key==QLatin1String("captureAudioMonitor"))
        impl_->engine.setCaptureAudioMonitoring(impl_->prefBool("captureAudioMonitor",true));
    // The replay buffer re-arms with what a recording would use.
    static const QStringList replayKeys{"replayEnabled", "replaySeconds", "recordBitrateMbps", "recordFps", "recordHevc", "recordCfr",
                                        "recordAudio", "recordMic", "recordMicDevice", "recordMicTrack", "recordMultipass"};
    if (replayKeys.contains(key)) syncReplay();
    if (key == u"recordMic" || key == u"recordMicDevice") syncMicrophoneCheck();
    if(key==QLatin1String("hdrFgCompatibility")){
        impl_->presentation.hdrFgCompatibility=impl_->prefBool("hdrFgCompatibility",false);
        impl_->engine.requestPresentation(impl_->presentation);
        emit presentationChanged();
    }
    if(key==QLatin1String("prewarmEnhancement")){
        impl_->engine.setEnhancementPrewarmEnabled(impl_->prefBool("prewarmEnhancement",false));
        if(impl_->prefBool("prewarmEnhancement",false))scheduleEnhancementPrewarm();
    }
    if(key==QLatin1String("gpuPriority")){
        const auto value=impl_->prefString("gpuPriority");
        // Unset means High (user default, 2026-11-13); saved choices stay explicit.
        gfx::requestGpuPriority(value==QLatin1String("normal")?gfx::GpuPriority::Normal:
                                value==QLatin1String("realtime")?gfx::GpuPriority::Realtime:gfx::GpuPriority::High);
    }
    if(key==QLatin1String("overlayCompat"))updateLiveCompanionCompat();
    if(key==QLatin1String("autoWindowsHdr"))syncAutoWindowsHdr(true);
    if(key==QLatin1String("fullscreenMemoryProtection")){impl_->engine.setFullscreenMemoryProtection(impl_->prefBool("fullscreenMemoryProtection",false));emit snapshotChanged();}
    if(key==QLatin1String("fullscreenFrameStats")||key==QLatin1String("fullscreenFrameStatsCorner")){
        const auto corner=impl_->prefs.value(QStringLiteral("fullscreenFrameStatsCorner"),1).toInt();
        impl_->engine.setFullscreenFrameStats(impl_->prefBool("fullscreenFrameStats",false)?std::clamp(corner,0,3):-1);
    }
    if(key==QLatin1String("captureShowAllFrameRates"))emit captureChanged();
    else if (key == QLatin1String("magewellLowLatency")) source::magewell::setLowLatencyPreference(impl_->prefBool("magewellLowLatency", false));
    else if (key == QLatin1String("blackmagicNativeCapture")) { if(impl_->captureListed)refreshCaptureDevices();emit captureChanged(); }
    else if (key == QLatin1String("language")) {
        const QString code = i18n::resolve(impl_->prefString("language"));
        if (!i18n::apply(code)) emit notice(tr("这个语言的翻译没有找到，界面保持简体中文"), true);
        const QString language = i18n::current();
        updateHanFontFallback(language);
        updateRunStatus();
        if (impl_->qmlEngine) {
            impl_->qmlEngine->setUiLanguage(language);
            impl_->qmlEngine->retranslate();
            // Strings the bridge builds itself (tr() in getters) follow once their
            // properties notify: every argument-free notify signal fires once.
            const QMetaObject* meta = metaObject();
            QSet<int> fired;
            for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
                const QMetaMethod notify = meta->property(i).notifySignal();
                if (notify.isValid() && notify.parameterCount() == 0 && !fired.contains(notify.methodIndex())) {
                    fired.insert(notify.methodIndex());
                    notify.invoke(this, Qt::DirectConnection);
                }
            }
            impl_->exportQueue.refresh();
        }
    }
    else if (key == QLatin1String("monitorGpu") || key == QLatin1String("computeOnMonitorGpu")) {
        if (key == QLatin1String("monitorGpu")) { impl_->resolveGpuMonitor(); impl_->gpuUtil = -1.0; emit perfChanged(); }
        const auto before = impl_->computeLuid;
        impl_->applyComputeGpu();
        if (impl_->computeLuid != before) {
            // Effect availability follows the compute GPU (NVIDIA-only effects on another card).
            (void)currentEffectCapabilities(true);
            // The chain is checked against the new card the way a restart checks it:
            // DLSS moves to an available backend, and stages the card cannot run are
            // switched off with their parameters kept.
            auto candidate = impl_->currentSession();
            const auto previous = candidate;
            // Switching back gives the list mode its frame generation again once the card runs it.
            const auto caps = currentEffectCapabilities();
            const auto runs = [&](const QString& id) { return caps.value(id).toMap().value("available").toBool(); };
            auto& active = candidate.configurations[size_t(candidate.active)];
            const bool listMode = !active.editor;
            const auto memory = impl_->prefs.value(QStringLiteral("computeFgMemory")).toMap();
            bool restored = false;
            if (listMode && !memory.isEmpty()) {
                const auto backend = engine::frameGenerationBackendFromSavedId(memory.value(QStringLiteral("backend")).toInt());
                const auto flow = engine::opticalFlowBackendFromSavedId(memory.value(QStringLiteral("flow")).toInt());
                if (runs(fgEffectId(backend))) {
                    active.fgBackend = backend;
                    active.chain.fgMultiplier = memory.value(QStringLiteral("multiplier")).toUInt();
                    if (flow != engine::OpticalFlowBackend::Nvidia || runs(QStringLiteral("flow0"))) active.opticalFlowBackend = flow;
                    impl_->prefs.remove(QStringLiteral("computeFgMemory"));
                    restored = true;
                    framedoubler::log::info("effect-availability", std::format("compute gpu switch restored backend={} multiplier={}",
                        engine::frameGenerationBackendName(backend), active.chain.fgMultiplier));
                }
            }
            QStringList disabled;
            for (auto& configuration : candidate.configurations) {
                const auto reason = disableUnavailableEffects(configuration);
                if (!reason.isEmpty()) disabled << reason;
            }
            const auto& before = previous.configurations[size_t(previous.active)];
            if (listMode && !restored && (before.fgBackend != active.fgBackend || before.opticalFlowBackend != active.opticalFlowBackend))
                impl_->prefs[QStringLiteral("computeFgMemory")] = QVariantMap{{QStringLiteral("backend"), int(before.fgBackend)},
                    {QStringLiteral("multiplier"), int(before.chain.fgMultiplier)}, {QStringLiteral("flow"), int(before.opticalFlowBackend)}};
            if (!impl_->savePrefs()) framedoubler::log::warn("ui-prefs", "compute gpu frame generation memory not saved");
            if (candidate != previous) {
                auto next = impl_->facade.pendingSettings();
                const auto& configuration = candidate.configurations[size_t(candidate.active)];
                configuration.apply(next);
                if (next.validate().empty() && impl_->facade.applySettings(next, engine::runtimeOrder(configuration.chain))) {
                    impl_->session = candidate;
                    impl_->restoreConfiguration(configuration);
                    impl_->revalidate();
                    impl_->options = engine::PlayerOptions::from(next, engine::runtimeOrder(impl_->activeRuntime()));
                    if (!impl_->persistSession()) framedoubler::log::warn("effect-availability", "compute gpu refit not saved");
                    emitChainChanged(); emit settingsChanged();
                } else framedoubler::log::warn("effect-availability", "compute gpu refit not accepted; chain unchanged");
                if (!disabled.isEmpty()) {
                    const auto message = tr("已关闭当前硬件或包不支持的效果，参数仍保留：") + disabled.join("; ");
                    framedoubler::log::warn("effect-availability", message.toStdString());
                    emit notice(message, false);
                }
            }
            emit effectCapabilitiesChanged(); emit fgChoicesChanged();
            // The low queue follows the new card's own control: the NVIDIA states
            // there, the plain switch elsewhere (the NVIDIA choice is kept).
            if (engine::syncNvidiaLowLatencyQueue(impl_->presentation, nvidiaLowLatencyAvailable())) applyPresentation();
            if (impl_->snapshot.running)
                emit notice(impl_->computeLuid ? tr("运算显卡已切换为「%1」，重新打开视频后生效").arg(impl_->computeGpuName)
                                               : tr("运算显卡已恢复默认（性能最强的显卡），重新打开视频后生效"), false);
        }
    }
}
QVariantList QmlPlayerBridge::gpuMonitorChoices() const {
    QVariantList out;
    out << QVariantMap{{"id", QString()}, {"label", tr("自动（独立显卡）")}};
    for (const auto& a : impl_->gpuAdapters) out << QVariantMap{{"id", a.id}, {"label", a.name}};
    return out;
}
QString QmlPlayerBridge::gpuMonitorName() const { return impl_->gpuMonitorName; }
QString QmlPlayerBridge::computeGpuHint() const {
    if (!impl_->prefBool("computeOnMonitorGpu", false)) return tr("关闭时增强、补帧和导出用性能最强的显卡");
    if (impl_->computeLuid) return tr("增强、补帧和导出都在「%1」上运行；切换后重新打开视频生效").arg(impl_->computeGpuName);
    return tr("上面选“自动”时仍用性能最强的显卡；选一块显卡后它也负责运算");
}
QString QmlPlayerBridge::uiLanguage() const { return i18n::current(); }
void QmlPlayerBridge::setQmlEngine(QQmlEngine* engine) {
    impl_->qmlEngine = engine;
    if (engine) engine->setUiLanguage(i18n::current());
}
QVariantList QmlPlayerBridge::audioDevices() const {
    QVariantList out;
    out << QVariantMap{{"id", QString()}, {"label", tr("跟随系统默认")}, {"isDefault", false}};
    const QString chosen = impl_->prefString("audioDevice");
    bool listed = chosen.isEmpty();
    for (const auto& e : impl_->audioEndpoints) {
        const QString id = QString::fromStdWString(e.id);
        listed = listed || id == chosen;
        out << QVariantMap{{"id", id}, {"label", QString::fromStdWString(e.name) + (e.isDefault ? tr(" · 当前默认") : QString())},
                           {"isDefault", e.isDefault}};
    }
    // A saved device that is unplugged stays visible, marked, instead of vanishing.
    if (!listed) out << QVariantMap{{"id", chosen}, {"label", tr("已保存的设备（未连接）")}, {"isDefault", false}, {"missing", true}};
    return out;
}
QString QmlPlayerBridge::audioOutputStatus() const {
    const auto bitstream = impl_->engine.hdmiBitstream().state();
    if (bitstream.status == sink::HdmiBitstreamStatus::Active) {
        const auto format = tr("%1 码流直通").arg(QString::fromLatin1(sink::bitstreamKindName(bitstream.codec)));
        return bitstream.endpoint.empty() ? format : QString::fromStdWString(bitstream.endpoint) + " · " + format;
    }
    const auto& a = impl_->audioActive;
    if (!a.valid) return tr("尚未打开音频输出");
    QString text = (a.name.empty() ? tr("(未命名设备)") : QString::fromStdWString(a.name)) + tr(" · %1 声道").arg(a.channels);
    if (a.downmix) text += tr(" · 下混");
    if (a.fallback) text = tr("所选设备不可用，已回落到系统默认：") + text;
    return text;
}
bool QmlPlayerBridge::audioOutputFallback() const { return impl_->audioActive.valid && impl_->audioActive.fallback; }
void QmlPlayerBridge::refreshAudioDevices() {
    impl_->audioEndpoints = sink::enumerateRenderEndpoints();
    impl_->audioActive = sink::activeRenderEndpoint();
    framedoubler::log::info("ui-audio", std::format("render endpoints={}", impl_->audioEndpoints.size()));
    emit audioDevicesChanged();
}
// --- shortcuts (P4-f) --------------------------------------------------------
namespace {
const QVariantMap& shortcutDefaults() {
    // Screenshot was Ctrl+S before 2026-10-27; saved custom keys are kept.
    static const QVariantMap d{{"playPause", "Space"}, {"fullscreen", "F"}, {"lock", "Ctrl+L"},
                               {"hold", "V"}, {"screenshot", "F7"}, {"record", "F8"}, {"replay", "F9"}, {"fullscreenStats", "F10"}, {"latencyToggle", "F11"}, {"toggleMode", "Tab"},
                               {"presetPrev", "F1"}, {"presetNext", "F2"}, {"fgMultiplierCycle", "F3"},
                               {"fgToggle", "F4"}, {"dedupToggle", "F5"}, {"enhanceToggle", "F6"}, {"clipMarker", QString{}},
                               {"micMute", QString{}}, {"replayToggle", QString{}}};
    return d;
}
}
QVariantMap QmlPlayerBridge::shortcuts() const {
    QVariantMap out = shortcutDefaults();
    const auto custom = impl_->prefs.value("shortcuts").toMap();
    QStringList taken;
    for (auto it = custom.begin(); it != custom.end(); ++it)
        if (out.contains(it.key())) {
            out[it.key()] = it.value();
            taken << it.value().toString();
        }
    // A default added later (F7/F8) may be a key the user already gave another
    // action: that action keeps it and the new one stays unbound until set.
    for (auto it = out.begin(); it != out.end(); ++it)
        if (!custom.contains(it.key()) && taken.contains(it.value().toString())) it.value() = QString();
    return out;
}
void QmlPlayerBridge::logShortcuts() {
    const auto keys = shortcuts();
    // At start and after every change: a field log then says which key each
    // action answers to (the 2026-11-08 recording report had no way to tell).
    const auto custom = impl_->prefs.value("shortcuts").toMap();
    std::string line, changed;
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        line += std::format("{}{}={}", line.empty() ? "" : " ", it.key().toStdString(),
                            it.value().toString().isEmpty() ? std::string("none") : it.value().toString().toStdString());
        if (custom.contains(it.key())) changed += (changed.empty() ? "" : ",") + it.key().toStdString();
    }
    framedoubler::log::info("ui-shortcuts", std::format("{} custom={}", line, changed.empty() ? std::string("none") : changed));
}
bool QmlPlayerBridge::setShortcut(const QString& action, const QString& sequence) {
    if (!shortcutDefaults().contains(action)) return false;
    const QKeySequence seq(sequence, QKeySequence::PortableText);
    const QString text = seq.toString(QKeySequence::PortableText);
    if (!sequence.isEmpty() && (seq.count() != 1 || text.isEmpty() || seq[0].key() == Qt::Key_unknown)) {
        emit notice(tr("无效的按键"), true);
        return false;
    }
    // Fixed keys in Main.qml, the help window and the file conversion trim: a binding
    // to one of them would make both shortcuts ambiguous, so neither would fire.
    static const QStringList reserved{"Esc", "F12", "Shift+F7", "Shift+F8", "Alt+Return", "Alt+Enter", "Home", "Left", "Right", "Up", "Down",
                                      "Ctrl+E", "Ctrl+F", "Alt+Left", "Alt+Right", "I", "O"};
    if (reserved.contains(text)) { emit notice(tr("%1 已被固定功能占用").arg(text), true); return false; }
    const auto current = shortcuts();
    for (auto it = current.begin(); it != current.end(); ++it)
        if (!text.isEmpty() && it.key() != action && it.value().toString() == text) {
            emit notice(tr("%1 已用于其他操作").arg(text), true); return false;
        }
    auto custom = impl_->prefs.value("shortcuts").toMap();
    custom[action] = text;
    const auto previous = impl_->prefs;
    impl_->prefs["shortcuts"] = custom;
    if (!impl_->savePrefs()) { impl_->prefs = previous; emit notice(tr("快捷键保存失败"), true); return false; }
    if (action == u"hold" && impl_->holdKeyDown) {
        impl_->holdKeyDown = false;
        holdOriginal(false);
    }
    framedoubler::log::info("ui-prefs", std::format("shortcut {}={}", action.toStdString(), text.toStdString()));
    logShortcuts();
    emit preferencesChanged();
    return true;
}
void QmlPlayerBridge::resetShortcuts() {
    const auto previous = impl_->prefs;
    impl_->prefs.remove("shortcuts");
    if (!impl_->savePrefs()) { impl_->prefs = previous; emit notice(tr("快捷键保存失败"), true); return; }
    if (impl_->holdKeyDown) {
        impl_->holdKeyDown = false;
        holdOriginal(false);
    }
    logShortcuts();
    emit preferencesChanged();
}
bool QmlPlayerBridge::obsGameCaptureActive() const { return qApp && qApp->property("frameDoublerObsGameCapture").toBool(); }
bool QmlPlayerBridge::overlayCompatActive() const { return qApp && qApp->property("frameDoublerOverlayCompat").toBool(); }
bool QmlPlayerBridge::softwareUiActive() const { return qApp && qApp->property("frameDoublerSoftwareUi").toBool(); }
bool QmlPlayerBridge::rivaTunerRunning() const { return gfx::rivaTunerRunning(); }
bool QmlPlayerBridge::presentationOverlayRunning() const {
    return gfx::rivaTunerRunning() || gfx::nvidiaOverlayRunning() || gfx::gamePPRunning() || gfx::douyinLiveCompanionRunning();
}
// The field hangs with 抖音直播伴侣 (2026-10-15) came with this process at Realtime GPU
// priority. OBS itself never asks for Realtime when hardware-accelerated GPU scheduling
// is on (High instead, libobs-d3d11 set_priority); the same class is used here while
// the companion runs, so neither program can hold the GPU off from the other.
void QmlPlayerBridge::updateLiveCompanionCompat() {
    const bool automatic = impl_->prefString("overlayCompat") != QLatin1String("off");
    const bool running = automatic && !GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_IGNORE_DOUYIN", nullptr, 0)
                         && gfx::douyinLiveCompanionRunning();
    if (running == impl_->liveCompanionCap) return;
    impl_->liveCompanionCap = running;
    gfx::setGpuPriorityCap(running ? gfx::GpuPriority::High : gfx::GpuPriority::Realtime);
    const auto status = gfx::gpuPriorityStatus();
    framedoubler::log::warn("overlay-hooks", std::format("Douyin live companion {}: GPU priority cap={} requested={} actual={}",
        running ? "running" : "gone", running ? "high" : "none", int(status.requested), status.actual));
    if (running && status.capped)
        emit notice(tr("检测到抖音直播伴侣：GPU 优先级暂时从“实时”降为“高”，避免两个程序争用显卡时卡死；直播伴侣退出后自动恢复"), false);
    emit preferencesChanged();
}

int QmlPlayerBridge::uiScaleActive() const { return qApp ? qApp->property("frameDoublerUiScale").toInt() : 0; }
void QmlPlayerBridge::openFeedbackPage() {
    copyDiagnostics();
    QDesktopServices::openUrl(QUrl(QString::fromLatin1(brand::kIssuesUrl)));
    emit notice(tr("诊断信息已复制，可直接粘贴到反馈里"), false);
}
void QmlPlayerBridge::openReleasesPage() {
    QDesktopServices::openUrl(QUrl(QString::fromLatin1(brand::kReleasesUrl)));
}
QObject* QmlPlayerBridge::updates() const { return updates_; }
bool QmlPlayerBridge::eventFilter(QObject* watched, QEvent* event) {
    const auto type = event->type();
    // Remembered for the record trigger log only; the event goes on unchanged.
    if (type == QEvent::ShortcutOverride) {
        const auto* key = static_cast<QKeyEvent*>(event);
        auto& seen = impl_->lastShortcutKey;
        seen.key = key->key(); seen.modifiers = int(key->modifiers());
        seen.virtualKey = key->nativeVirtualKey(); seen.scanCode = key->nativeScanCode();
        seen.autoRepeat = key->isAutoRepeat(); seen.atMs = QDateTime::currentMSecsSinceEpoch();
        seen.window = watched->objectName().isEmpty() ? QString::fromLatin1(watched->metaObject()->className()) : watched->objectName();
    }
    if (type == QEvent::KeyPress || type == QEvent::KeyRelease) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (!key->isAutoRepeat() && qobject_cast<QWindow*>(watched)) {
            const QKeySequence hold(shortcuts().value("hold").toString(), QKeySequence::PortableText);
            const int pressed = key->key() | int(key->modifiers() & ~Qt::KeypadModifier);
            // Typing into a text field never compares.
            const QObject* focus = QGuiApplication::focusObject();
            const bool typing = focus && (focus->inherits("QQuickTextInput") || focus->inherits("QQuickTextEdit"));
            // The walkthrough owns keyboard input, including custom hold-to-compare bindings.
            const bool onboarding = watched->property("onboardingActive").toBool();
            if (!hold.isEmpty() && hold[0].toCombined() == pressed && !typing && !onboarding &&
                !watched->property("rebindingShortcut").toBool() && impl_->prefBool("holdCompare", true)) {
                const bool down = type == QEvent::KeyPress;
                if (down != impl_->holdKeyDown) { impl_->holdKeyDown = down; holdOriginal(down); }
                return true;
            }
            if (type == QEvent::KeyRelease && impl_->holdKeyDown && !hold.isEmpty() && key->key() == hold[0].key()) {
                impl_->holdKeyDown = false; holdOriginal(false);
            }
        }
    } else if (type == QEvent::ApplicationDeactivate && impl_->holdKeyDown) {
        impl_->holdKeyDown = false; holdOriginal(false);
    }
    return QObject::eventFilter(watched, event);
}
// Remembered playback positions: files only, the last 40, saved on switch/stop/exit.
void QmlPlayerBridge::rememberPosition(bool flush) {
    const auto& s = impl_->snapshot;
    const QString file = QString::fromStdWString(impl_->sourceLabel);
    if (s.running && !s.image && !s.capture && s.duration > 0 && !file.isEmpty() && QFileInfo(file).isFile()) {
        auto positions = impl_->prefs.value("positions").toMap();
        const double at = s.position;
        if (at >= 0.5 && at < s.duration - 0.5) positions[file] = QVariantMap{{"at", at}, {"t", QDateTime::currentSecsSinceEpoch()}};
        else positions.remove(file);   // finished or barely started: next time from the top
        while (positions.size() > 40) {
            auto oldest = positions.begin();
            for (auto it = positions.begin(); it != positions.end(); ++it)
                if (it.value().toMap().value("t").toLongLong() < oldest.value().toMap().value("t").toLongLong()) oldest = it;
            positions.erase(oldest);
        }
        impl_->prefs["positions"] = positions;
    }
    if (flush) impl_->savePrefs();
}

QString QmlPlayerBridge::screenshotDirectory() const {
    const QString chosen = impl_->prefString("screenshotDir");
    if (!chosen.isEmpty()) return chosen;
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(QString::fromWCharArray(brand::kFilePrefixW));
}
QString QmlPlayerBridge::lastScreenshot() const { return impl_->lastScreenshot; }
QString QmlPlayerBridge::dataDirectory() const { return QString::fromStdWString(impl_->dataDir.wstring()); }
// main() records the file it actually opened (it falls back to a per-process name).
QString QmlPlayerBridge::logFile() const { return qApp ? qApp->property("frameDoublerLogFile").toString() : QString(); }
void QmlPlayerBridge::chooseScreenshotDirectory() {
    const QString dir = QFileDialog::getExistingDirectory(nullptr, tr("选择截图目录"), screenshotDirectory());
    if (!dir.isEmpty()) setPreference(QStringLiteral("screenshotDir"), dir);
}
void QmlPlayerBridge::openScreenshotDirectory() {
    const QString dir = screenshotDirectory();
    QDir().mkpath(dir);
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(dir))) emit notice(tr("无法打开目录：%1").arg(dir), true);
}
void QmlPlayerBridge::openLogFolder() {
    const QString file = logFile();
    const QString dir = file.isEmpty() ? QString() : QFileInfo(file).absolutePath();
    if (dir.isEmpty() || !QDesktopServices::openUrl(QUrl::fromLocalFile(dir))) emit notice(tr("日志目录不可用"), true);
}
void QmlPlayerBridge::openDataFolder() {
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(dataDirectory()))) emit notice(tr("无法打开数据目录"), true);
}

// --- P5 (2026-09-29): headers, colour history, export rows, presets -------
QString QmlPlayerBridge::sourceKind() const {
    const auto& s = impl_->snapshot;
    if (!hasSource()) return {};
    if (s.image) return QStringLiteral("image");
    if (!impl_->liveKind.isEmpty()) return impl_->liveKind;
    if (s.capture) return QStringLiteral("capture");
    return QStringLiteral("file");
}
QString QmlPlayerBridge::sourceTitle() const {
    const QString kind = sourceKind();
    if (kind.isEmpty()) return {};
    if (kind == QLatin1String("file") || kind == QLatin1String("image")) return sourceName();
    if (kind == QLatin1String("capture")) {
        const QString name = impl_->prefString("captureDeviceName");
        return tr("采集卡 · %1").arg(name.isEmpty() ? impl_->liveLabel : name);
    }
    return sourceName();
}
// "1080p60" / "1080p59.94": the reported height and nominal rate only.
QString QmlPlayerBridge::sourceRateText() const {
    const auto& s = impl_->snapshot;
    if (!s.sourceHeight) return {};
    if (s.image) return QStringLiteral("%1×%2").arg(s.sourceWidth).arg(s.sourceHeight);
    const double fps = s.nominalSourceFps;
    if (fps <= 0.0) return QStringLiteral("%1p").arg(s.sourceHeight);
    const bool whole = std::abs(fps - std::round(fps)) < 0.01;
    return QStringLiteral("%1p%2").arg(s.sourceHeight)
        .arg(whole ? QString::number(int(std::round(fps))) : QString::number(fps, 'f', 2));
}
QString QmlPlayerBridge::sourceFormatText() const {
    QStringList parts;
    const QString rate = sourceRateText();
    if (rate.isEmpty()) return {};
    parts << rate;
    if (sourceKind() == QLatin1String("capture")) {
        for (const auto& f : impl_->captureFormatList)
            if (f.key == impl_->captureFormatKey) {
                const QString label = uiText(f.label);
                const int dot = label.lastIndexOf(QString::fromUtf8("·"));
                if (dot >= 0) parts << label.mid(dot + 1).trimmed();
                break;
            }
    }
    const QString colour = colorStatus();
    if (!colour.isEmpty()) parts << colour.section(QString::fromUtf8(" → "), 0, 0).trimmed();
    return parts.join(QString::fromUtf8(" · "));
}

bool QmlPlayerBridge::colourCanUndo() const { return !impl_->colourUndo.empty(); }
bool QmlPlayerBridge::colourCanRedo() const { return !impl_->colourRedo.empty(); }
bool QmlPlayerBridge::colourCanPaste() const { return impl_->colourClip.has_value(); }
namespace {
bool isColourNode(const engine::EffectChain& chain, int index) {
    return index >= 0 && uint32_t(index) < chain.nodeCount && chain.nodes[index].type == engine::EffectType::Color;
}
}
// Undo and redo re-commit a stored state through the normal path (validation,
// chain rebuild), marked as a replay so it does not push history of its own.
bool QmlPlayerBridge::colourUndo() {
    while (!impl_->colourUndo.empty()) {
        const auto step = impl_->colourUndo.back();
        impl_->colourUndo.pop_back();
        if (!isColourNode(impl_->chain, step.index)) continue;
        impl_->selectedColour = step.index;
        const auto current = selectedColourSettings();
        impl_->colourReplaying = true;
        const bool ok = commitColour(step.colour);
        impl_->colourReplaying = false;
        if (ok) impl_->colourRedo.push_back({step.index, current});
        impl_->colourLastIndex = -1;
        framedoubler::log::info("ui-colour", std::format("undo layer={} ok={} left={}", step.index, ok, impl_->colourUndo.size()));
        emit settingsChanged();
        return ok;
    }
    emit settingsChanged();
    return false;
}
bool QmlPlayerBridge::colourRedo() {
    while (!impl_->colourRedo.empty()) {
        const auto step = impl_->colourRedo.back();
        impl_->colourRedo.pop_back();
        if (!isColourNode(impl_->chain, step.index)) continue;
        impl_->selectedColour = step.index;
        const auto current = selectedColourSettings();
        impl_->colourReplaying = true;
        const bool ok = commitColour(step.colour);
        impl_->colourReplaying = false;
        if (ok) impl_->colourUndo.push_back({step.index, current});
        impl_->colourLastIndex = -1;
        framedoubler::log::info("ui-colour", std::format("redo layer={} ok={}", step.index, ok));
        emit settingsChanged();
        return ok;
    }
    emit settingsChanged();
    return false;
}
void QmlPlayerBridge::colourCopy() {
    if (impl_->colourIndex() < 0) { emit notice(tr("处理链中没有调色节点"), true); return; }
    impl_->colourClip = selectedColourSettings();
    framedoubler::log::info("ui-colour", "copy");
    emit settingsChanged();
    emit notice(tr("已复制调色参数"), false);
}
bool QmlPlayerBridge::colourPaste() {
    if (!impl_->colourClip) return false;
    auto next = *impl_->colourClip;
    next.enabled = selectedColourSettings().enabled;   // paste the grade, not the switch
    impl_->colourLastIndex = -1;                        // a paste is its own step
    const bool ok = commitColour(next);
    framedoubler::log::info("ui-colour", std::format("paste ok={}", ok));
    return ok;
}

QVariantList QmlPlayerBridge::exportItems() const {
    QVariantList result;for(int i=0;i<impl_->exportQueue.count();++i)result<<impl_->exportQueue.get(i);return result;
}
QObject* QmlPlayerBridge::exportQueueModel() const{return &impl_->exportQueue;}
QObject* QmlPlayerBridge::filePreview() const{return &impl_->filePreview;}
QVariantMap QmlPlayerBridge::exportSelectedInfo() const{
    const auto* item=impl_->exportQueue.queue().find(impl_->exportQueue.selectedId());
    if(!item||item->inspected!=item->revision)return {};
    QVariantMap result=QmlExportQueueModel::sourceInfo(item->info);
    if(!result.isEmpty()){result["name"]=QFileInfo(utf8Of(item->input)).fileName();result["path"]=utf8Of(item->input);}
    if (item->state == engine::ExportItemState::Failed || !item->info.error.empty()) result["error"] = uiText(item->note);
    return result;
}
int QmlPlayerBridge::exportContainer()const{return impl_->exportContainer;}
void QmlPlayerBridge::setExportContainer(int value){
    if(value<0||value>1||value==impl_->exportContainer)return;
    impl_->exportContainer=value;impl_->exportQueue.queue().setContainer(static_cast<engine::ExportContainer>(value));
    impl_->exportQueue.refresh();
}
int QmlPlayerBridge::exportReadyCount()const{return int(impl_->exportQueue.queue().readyCount());}
bool QmlPlayerBridge::exportSelectionEditable()const{
    const auto* item=impl_->exportQueue.queue().find(impl_->exportQueue.selectedId());
    return item&&item->state!=engine::ExportItemState::Running&&item->state!=engine::ExportItemState::Queued&&item->state!=engine::ExportItemState::Missing;
}
int QmlPlayerBridge::exportAudioPolicy()const{
    const auto* item=impl_->exportQueue.queue().find(impl_->exportQueue.selectedId());return item?int(item->media.audio.policy):1;
}
int QmlPlayerBridge::exportSubtitlePolicy()const{
    const auto* item=impl_->exportQueue.queue().find(impl_->exportQueue.selectedId());return item?int(item->media.subtitles.policy):1;
}
QVariantList QmlPlayerBridge::exportTracks()const{
    QVariantList result;const auto* item=impl_->exportQueue.queue().find(impl_->exportQueue.selectedId());if(!item)return result;
    for(const auto& track:item->info.tracks){const auto& selection=track.audio?item->media.audio:item->media.subtitles;
        const bool selected=selection.policy==engine::ExportTrackPolicy::All||selection.contains(track.index);
        result<<QVariantMap{{"index",track.index},{"audio",track.audio},{"selected",selected},{"compatible",track.compatible},
            {"label",QStringLiteral("%1 · %2 · %3%4").arg(track.index).arg(utf8Of(track.codec)).arg(utf8Of(track.language)).arg(track.channels?tr(" · %1 声道").arg(track.channels):QString())},
            {"title",utf8Of(track.title)},{"action",uiText(track.action)}};
    }
    return result;
}
void QmlPlayerBridge::setExportTrackPolicy(bool audio,int policy){
    if(policy<1||policy>3)return;
    auto& queue=impl_->exportQueue.queue();const auto id=impl_->exportQueue.selectedId();const auto* item=queue.find(id);if(!item)return;
    engine::ExportTrackSelection selection;selection.policy=static_cast<engine::ExportTrackPolicy>(policy);
    if(selection.policy==engine::ExportTrackPolicy::Selected){
        for(const auto& track:item->info.tracks)if(track.audio==audio){selection.indices[0]=track.index;selection.count=1;break;}
        if(!selection.count){emit notice(tr("该文件没有可选轨道"),true);return;}
    }
    if(queue.setTracks(id,audio,selection))impl_->exportQueue.refresh();
}
void QmlPlayerBridge::toggleExportTrack(bool audio,int index,bool keep){
    auto& queue=impl_->exportQueue.queue();const auto id=impl_->exportQueue.selectedId();const auto* item=queue.find(id);if(!item)return;
    const auto& previous=audio?item->media.audio:item->media.subtitles;
    engine::ExportTrackSelection selection;selection.policy=engine::ExportTrackPolicy::Selected;
    for(const auto& track:item->info.tracks)if(track.audio==audio){
        // Leaving "all" keeps what "all" actually carried: tracks it skipped for
        // this container stay out instead of turning into a hard failure.
        const bool selected=track.index==index?keep:previous.policy==engine::ExportTrackPolicy::All?track.compatible:previous.contains(track.index);
        if(selected){if(selection.count>=selection.indices.size()){emit notice(tr("手动选择最多 64 条；保留全部不限制轨道数量"),true);return;}selection.indices[selection.count++]=track.index;}
    }
    if(!selection.count)selection.policy=engine::ExportTrackPolicy::None;
    if(queue.setTracks(id,audio,selection))impl_->exportQueue.refresh();
}
void QmlPlayerBridge::previewExportItem(qulonglong id){
    const auto* item=impl_->exportQueue.queue().find(id);if(!item)return;
    if(item->inspected!=item->revision)return;
    if(!item->info.error.empty()){emit notice(uiText(item->info.error),true);return;}
    const QString input=utf8Of(item->input);const double start=item->start,end=item->end;
    // A separate decoder: the capture keeps running.
    if(input!=impl_->filePreview.path()||!impl_->filePreview.error().isEmpty())impl_->filePreview.open(input,start);
    impl_->exportQueue.setSelectedId(id);impl_->exportTrimStartSeconds=start;impl_->exportTrimEndSeconds=end;
    emit exportChanged();
}
bool QmlPlayerBridge::exportCompletionSound()const{return impl_->prefs.value(QStringLiteral("exportCompletionSound"),true).toBool();}
void QmlPlayerBridge::setExportCompletionSound(bool enabled){
    const auto previous=impl_->prefs;impl_->prefs[QStringLiteral("exportCompletionSound")]=enabled;
    if(!impl_->savePrefs()){impl_->prefs=previous;emit notice(tr("提示音设置保存失败"),true);}
    emit exportChanged();
}
void QmlPlayerBridge::clearFinishedExportItems() {
    auto& model = impl_->exportQueue;
    for (int row = model.count() - 1; row >= 0; --row) {
        const auto& item = model.queue().items()[row];
        if (item.state == engine::ExportItemState::Done) model.removeItem(item.id);
    }
}
// A thumbnail of any file (export queue rows), through the same provider.
QString QmlPlayerBridge::fileThumbnailId(const QString& path, double seconds) const {
    if (path.isEmpty()) return {};
    return QStringLiteral("image://framedoubler-thumb/file/%1/%2/%3")
        .arg(impl_->thumbnailGeneration)
        .arg(QString::fromLatin1(path.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals)))
        .arg(qint64(std::max(0.0, seconds) * 1000.0));
}

QString QmlPlayerBridge::capturePreviewUrl() const {
    const auto& s = impl_->snapshot;
    if (!s.running || s.posterRgba.empty() || !s.posterWidth || !s.posterHeight) return {};
    if (impl_->posterSession != s.sessionId || impl_->posterUrl.isEmpty()) {
        const QImage image(s.posterRgba.data(), int(s.posterWidth), int(s.posterHeight), int(s.posterWidth * 4),
                           QImage::Format_RGBA8888);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        impl_->posterSession = s.sessionId;
        impl_->posterUrl = png.isEmpty() ? QString()
                                         : QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64());
    }
    return impl_->posterUrl;
}
QString QmlPlayerBridge::captureSignalLevel() const {
    const auto& s = impl_->snapshot;
    if (s.captureDriverWaitMs) return QStringLiteral("warn");
    if (!s.running || !s.capture) return QStringLiteral("idle");
    if (s.captureRecovering) return QStringLiteral("warn");
    if (s.captureSampledBlack) return QStringLiteral("warn");
    return s.captureFps > 0.5 ? QStringLiteral("ok") : QStringLiteral("warn");
}
QString QmlPlayerBridge::captureSignalText() const {
    const auto& s = impl_->snapshot;
    if (s.captureDriverWaitMs) return tr("等待采集卡驱动");
    if (captureSignalLevel() == QLatin1String("idle")) return tr("未连接");
    if (s.captureRecovering) return tr("正在恢复");
    if (s.captureFps > 0.5 && s.captureSampledBlack) return tr("收到黑帧 · 检查输入制式");
    return s.captureFps > 0.5 ? tr("正在收帧") : tr("等待信号");
}
// Before the first frame a running session still counts as connecting.
QString QmlPlayerBridge::captureState() const {
    static const QString forced = qEnvironmentVariable("FRAMEDOUBLER_TEST_CAPTURE_STATE");
    if (!forced.isEmpty()) return forced;
    const auto& s = impl_->snapshot;
    const bool capture = s.capture || impl_->liveKind == QLatin1String("capture");
    if (s.captureDriverWaitMs) return QStringLiteral("driver");
    if (!liveOpeningText().isEmpty()) return QStringLiteral("opening");
    if (s.failed && capture && !s.running) return QStringLiteral("failed");
    if (!s.running || !capture) return QStringLiteral("idle");
    if (s.captureRecovering) return QStringLiteral("recovering");
    if (s.captureFps <= 0.5) return s.captureReceived ? QStringLiteral("nosignal") : QStringLiteral("opening");
    if (s.captureSampledBlack) return QStringLiteral("black");
    return QStringLiteral("live");
}
QString QmlPlayerBridge::captureStateText() const {
    const QString state = captureState();
    if (state == u"opening") return tr("연결 중");
    if (state == u"driver") return tr("等待采集卡驱动");
    if (state == u"live") return tr("캡처 중");
    if (state == u"nosignal") return tr("신호 없음");
    if (state == u"black") return tr("검은 화면 수신");
    if (state == u"recovering") return tr("正在恢复");
    if (state == u"failed") return tr("연결 끊김");
    return tr("입력 없음");
}
QString QmlPlayerBridge::captureStateLevel() const {
    const QString state = captureState();
    if (state == u"live") return QStringLiteral("ok");
    if (state == u"failed") return QStringLiteral("err");
    if (state == u"idle") return QStringLiteral("idle");
    return QStringLiteral("warn");
}
QString QmlPlayerBridge::captureStateHint() const {
    const QString state = captureState();
    const auto& s = impl_->snapshot;
    if (state == u"opening") {
        const QString opening = liveOpeningText();
        return opening.isEmpty() ? tr("첫 화면을 기다리는 중입니다.") : opening;
    }
    if (state == u"driver") return statusText();
    if (state == u"nosignal") return tr("콘솔 전원과 HDMI 연결을 확인하세요. 신호가 들어오면 바로 표시합니다.");
    if (state == u"black") return tr("검은 화면만 들어옵니다. 로딩 화면이 아니면 콘솔의 HDCP 설정과 출력 해상도를 확인하세요.");
    if (state == u"recovering")
        return tr("캡처 카드를 다시 여는 중입니다(%1번째). 화면이 돌아오면 그대로 이어집니다.").arg(std::max(1u, unsigned(s.captureReconnectAttempts)));
    if (state == u"failed") {
        const QString reason = s.failed ? statusText() : QString();
        return reason.isEmpty() ? tr("다시 연결하거나 캡처 카드 설정을 확인하세요.") : reason;
    }
    return {};
}

QString QmlPlayerBridge::captureRecoveryAction() const {
    if (captureState() != u"failed") return {};
    const auto status = QString::fromStdWString(impl_->snapshot.status);
    if (status.contains(u"0x80070005", Qt::CaseInsensitive)) return QStringLiteral("permission");
    if (status.contains(u"0x80040200", Qt::CaseInsensitive) ||
        status.contains(u"0x80040207", Qt::CaseInsensitive) ||
        status.contains(u"0x80040217", Qt::CaseInsensitive) ||
        status.contains(u"0x8004022A", Qt::CaseInsensitive)) return QStringLiteral("format");
    return QStringLiteral("refresh");
}

void QmlPlayerBridge::importPresetDialog() {
    const QString path = QFileDialog::getOpenFileName(nullptr, tr("导入预设"), QString(),
                                                      tr("FrameDoubler 预设 (*.vpreset);;所有文件 (*)"));
    if (!path.isEmpty()) importPreset(path);
}
bool QmlPlayerBridge::importPreset(const QString& path) {
    std::wstring name;
    auto& library = impl_->facade.presets();
    const bool ok = library.importFile(std::filesystem::path(wideOf(path)), name);
    framedoubler::log::info("ui-preset", std::format("import ok={} name={}", ok, utf8Of(name).toStdString()));
    if (!ok) { emit notice(tr("导入失败：%1").arg(uiText(library.error())), true); return false; }
    emit presetsChanged();
    emit notice(tr("已导入预设：%1").arg(utf8Of(name)), false);
    return true;
}
void QmlPlayerBridge::exportPresetDialog(int index) {
    const auto& entries = impl_->facade.presets().entries();
    if (index < 0 || size_t(index) >= entries.size()) return;
    const QString path = QFileDialog::getSaveFileName(nullptr, tr("导出预设"),
                                                      utf8Of(entries[size_t(index)].name) + QStringLiteral(".vpreset"),
                                                      tr("FrameDoubler 预设 (*.vpreset)"));
    if (!path.isEmpty()) exportPreset(index, path);
}
bool QmlPlayerBridge::exportPreset(int index, const QString& path) {
    auto& library = impl_->facade.presets();
    if (index < 0 || size_t(index) >= library.entries().size()) return false;
    const bool ok = library.exportEntry(size_t(index), std::filesystem::path(wideOf(path)));
    framedoubler::log::info("ui-preset", std::format("export index={} ok={}", index, ok));
    if (!ok) { emit notice(tr("导出失败：%1").arg(uiText(library.error())), true); return false; }
    emit notice(tr("预设已导出到：%1").arg(QDir::toNativeSeparators(path)), false);
    return true;
}

QString QmlPlayerBridge::liveOpeningText() const {
    if (!impl_->pendingLiveText.isEmpty()) return impl_->pendingLiveText;
    const auto& s = impl_->snapshot;
    if (!s.running && s.captureDriverWaitMs) return statusText();
    if (s.running || s.failed || s.transport != engine::TransportState::Opening) return {};
    const QString status = framedoubler::ui::i18n::text(s.status);
    if (impl_->liveKind == QLatin1String("screen")) return tr("正在开始屏幕捕获…");
    if (s.capture) return tr("正在打开采集设备…");
    return {};
}


} // namespace framedoubler::ui
