// QML bridge: Core responsibilities.
#include "QmlPlayerBridge_p.h"
#include "GameCover.h"
#include "GameSubAssets.h"
#include "GameSubController.h"
#include "GameSubHudRenderer.h"
#include "LiveGameCaptions.h"
#include "framedoubler/sink/AudioGain.h"
#include "framedoubler/engine/MicrophoneCapture.h"
#include "framedoubler/engine/RecordingTimeLeft.h"
#include "framedoubler/ui/NvidiaVrrProfileController.h"
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTextLayout>
#include <cmath>

namespace framedoubler::ui {

QString QmlPlayerBridge::appName() const { return QString::fromLatin1(brand::kProductName); }
QString QmlPlayerBridge::version() const { return QStringLiteral(FRAMEDOUBLER_DISPLAY_VERSION); }

QVariantMap QmlPlayerBridge::captionFonts() const {
    static const QVariantMap fonts = [] {
        QVariantMap result{{QStringLiteral("pretendard"), QGuiApplication::font().family()}};
        const struct { const char* id; const char* file; } bundled[] = {
            {"nanum", ":/fonts/NanumSquareNeo-Variable.ttf"},
            {"suite", ":/fonts/SUITE-Variable.ttf"},
        };
        for (const auto& font : bundled) {
            const auto families = QFontDatabase::applicationFontFamilies(
                QFontDatabase::addApplicationFont(QString::fromLatin1(font.file)));
            if (!families.isEmpty()) result.insert(QString::fromLatin1(font.id), families.front());
            else log::warn("caption-font", std::format("bundled font {} could not be loaded", font.file));
        }
        for (const auto& family : {QStringLiteral("Malgun Gothic"), QStringLiteral("맑은 고딕")}) {
            if (QFontDatabase::hasFamily(family)) {
                result.insert(QStringLiteral("malgun"), family);
                break;
            }
        }
        return result;
    }();
    return fonts;
}

QObject* QmlPlayerBridge::gameSubAssets() {
    if (!gameSubAssets_) {
        gameSubAssets_ = new GameSubAssets(librariesRoot_, downloadRoot_, QUrl(QString::fromLatin1(brand::kGameSubCatalogUrl)),
                                          this, QString::fromStdWString(impl_->dataDir.wstring()));
    }
    return gameSubAssets_;
}

QObject* QmlPlayerBridge::gameSub() {
    if (!gameSub_) {
        auto* assets = static_cast<GameSubAssets*>(gameSubAssets());
        auto* controller = new GameSubController(*assets, this);
        gameSub_ = controller;
        const auto restoreEnabled = [this, controller] {
            controller->setEnabled(impl_->prefs.value(QStringLiteral("gameSubEnabled"), false).toBool());
        };
        restoreEnabled();
        connect(assets, &GameSubAssets::packagesChanged, controller, restoreEnabled);
        connect(controller, &GameSubController::enabledRequested, this, [this, controller](bool enabled) {
            if (setPreference(QStringLiteral("gameSubEnabled"), enabled))
                controller->setEnabled(enabled);
        });
        const auto& snapshot = impl_->snapshot;
        controller->setCapture(snapshot.capture && snapshot.transport == engine::TransportState::Playing,
                               snapshot.sessionId);
        const auto apply = [this, controller] {
            controller->setOffsetMs(impl_->prefs.value(QStringLiteral("gameSubOffset")).toInt());
            controller->setNpcCompletion(impl_->prefs.value(QStringLiteral("gameSubNpcCompletion")).toBool());
        };
        apply();
        connect(this, &QmlPlayerBridge::preferencesChanged, controller, apply);
    }
    return gameSub_;
}

QSize QmlPlayerBridge::subtitleOutputSize() const {
    const auto& output = impl_->snapshot.metrics.resolution.output;
    if (output.width && output.height) return QSize(int(output.width), int(output.height));
    return QSize(sourceWidth(), sourceHeight());
}

bool QmlPlayerBridge::renderGameSubChannelHud(const QUrl& source, QSize canvas, const QVariantMap& state) {
    if (!gameSubHudRenderer_)
        gameSubHudRenderer_ = new GameSubHudRenderer(impl_->engine.subtitleOverlays().gameSubHud, this);
    return static_cast<GameSubHudRenderer*>(gameSubHudRenderer_)->update(source, canvas, state);
}

// Used only if the channel HUD cannot be initialized.
static void drawDispatchFallback(QPainter& painter, const QVariantMap& panel, QFont font, int page) {
    const double width = panel.value("width").toDouble();
    const double height = panel.value("height").toDouble();
    const double gap = height / 60;
    const double row = std::min(font.pixelSize() * 1.65, (height - 3 * gap) / 4);
    const double pad = row * .3;
    const double badge = std::min(width * .35, font.pixelSize() * 3.5);
    const double textWidth = width - badge - 3 * pad;
    if (textWidth < 1 || row < 1) return;
    painter.save();
    painter.translate(panel.value("x").toDouble(), panel.value("y").toDouble());
    QFont labelFont = font;
    labelFont.setPixelSize(std::max(1, qRound(font.pixelSize() * .7)));
    for (const auto& item : panel.value("lines").toList()) {
        const auto line = item.toMap();
        const bool report = line.value("muted").toBool();
        const QString label = line.value("speaker").toString();
        const auto text = line.value("body", line.value("text")).toString().simplified();
        const double h = report ? 2 * row : row;
        painter.setPen(QColor(255, 255, 255, 102));
        painter.setBrush(QColor(14, 14, 14, 153));
        painter.drawRoundedRect(QRectF(.5, .5, width - 1, h - 1), report ? 8 : 2, report ? 8 : 2);
        if (!report) {
            painter.setPen(QColor(170, 204, 238));
            painter.setFont(labelFont);
            const QRectF tag(pad, row * .12, badge, row * .76);
            painter.drawRect(tag);
            painter.drawText(tag, Qt::AlignCenter, label);
        }
        const double x = report ? pad : badge + 2 * pad;
        QTextLayout layout(text, font);
        QTextOption option(Qt::AlignHCenter);
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        while (true) {
            auto segment = layout.createLine();
            if (!segment.isValid()) break;
            segment.setLineWidth(width - x - pad);
        }
        layout.endLayout();
        painter.setPen(Qt::white);
        const int rows = report ? 2 : 1;
        if (layout.lineCount()) {
            const int first = page % ((layout.lineCount() + rows - 1) / rows) * rows;
            const int count = std::min(rows, layout.lineCount() - first);
            for (int i = 0; i < count; ++i) {
                const auto segment = layout.lineAt(first + i);
                segment.draw(&painter, QPointF(x, (h - count * row) / 2 + row * i + (row - segment.height()) / 2));
            }
        }
        painter.translate(0, h + gap);
    }
    painter.restore();
}

void QmlPlayerBridge::renderSubtitleOverlay(QSize canvas, const QVariantList& panels,
                                           const QString& family, const QString& style, int opacity, bool gameSub) {
    if (gameSub && gameSubHudRenderer_) static_cast<GameSubHudRenderer*>(gameSubHudRenderer_)->stop();
    if(canvas.isEmpty()||panels.isEmpty()){clearSubtitleOverlay(gameSub);return;}
    QImage image(canvas,QImage::Format_RGBA8888_Premultiplied);
    if(image.isNull()){clearSubtitleOverlay(gameSub);return;}
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    for(const auto& entry:panels){
        const auto panel=entry.toMap();
        const double width=panel.value("width").toDouble(), height=panel.value("height").toDouble();
        const double panelScale=panel.value("scale").toDouble();
        if(width<=22||height<=12||panelScale<=0)continue;
        const int bodySize=panel.value("bodySize").toInt();
        const bool centered=panel.value("centered").toBool();
        const bool rightAligned=panel.value("rightAligned").toBool();
        const auto lines=panel.value("lines").toList();
        const auto makeFont=[&](int size,QFont::Weight weight){
            QFont font(family);
            font.setPixelSize(std::max(1,size));
            font.setWeight(weight);
            font.setHintingPreference(QFont::PreferNoHinting);
            return font;
        };
        const int dispatchPage = panel.value("dispatchPage", -1).toInt();
        if (gameSub && dispatchPage >= 0) {
            drawDispatchFallback(painter, panel, makeFont(bodySize, QFont::Medium), dispatchPage);
            continue;
        }
        const auto lineFont=[&](const QVariantMap& line,bool title=false){
            const int size=line.value("pixelSize",bodySize).toInt();
            if(title)return makeFont(std::max(10,qRound(size*.76)),QFont::Medium);
            if(line.value("muted").toBool())return makeFont(std::max(10,qRound(size*.82)),QFont::Medium);
            return makeFont(size,QFont::DemiBold);
        };
        double widest=0;
        for(const auto& value:lines){
            const auto line=value.toMap();
            const auto title=line.value("title").toString();
            if(!title.isEmpty())widest=std::max(widest,QFontMetricsF(lineFont(line,true)).horizontalAdvance(title));
            const auto body=line.value("text").toString();
            const QFontMetricsF metrics(lineFont(line));
            for(const auto part:QStringView(body).split(u'\n'))
                widest=std::max(widest,metrics.horizontalAdvance(part.toString()));
        }
        const double textWidth=std::min(width-22,double(qCeil(widest)));
        if(textWidth<=0)continue;
        const double boxWidth=textWidth+22;
        const double inset=centered?(width-boxWidth)/2:rightAligned?width-boxWidth:0;
        painter.save();
        painter.translate(panel.value("x").toDouble()+panelScale*inset,panel.value("y").toDouble());
        painter.scale(panelScale,panelScale);
        if(style==QLatin1String("background")){
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0,0,0,(255*std::clamp(opacity,0,100)+50)/100));
            painter.drawRoundedRect(QRectF(0,0,boxWidth,height),7,7);
        }
        painter.setClipRect(QRectF(0,0,boxWidth,height));
        double y=6;
        const auto drawText=[&](QString text,const QFont& font,int maxLines,QColor color=Qt::white){
            if(text.isEmpty())return;
            text.replace(u'\n', QChar::LineSeparator);
            QTextLayout layout(text,font);
            QTextOption option(centered?Qt::AlignHCenter:rightAligned?Qt::AlignRight:Qt::AlignLeft);
            option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
            layout.setTextOption(option);
            double lineY=0;
            layout.beginLayout();
            for(int i=0;maxLines==0||i<maxLines;++i){
                auto line=layout.createLine();
                if(!line.isValid())break;
                line.setLineWidth(textWidth);
                line.setPosition(QPointF(0,lineY));
                lineY+=line.height();
            }
            layout.endLayout();
            const QPointF position(11,y);
            if(style==QLatin1String("outline")){
                constexpr QPointF directions[]{
                    {1,0}, {-1,0}, {0,1}, {0,-1},
                    {.707,.707}, {.707,-.707}, {-.707,.707}, {-.707,-.707},
                    {.924,.383}, {.924,-.383}, {-.924,.383}, {-.924,-.383},
                    {.383,.924}, {.383,-.924}, {-.383,.924}, {-.383,-.924}
                };
                const double radius=std::clamp(font.pixelSize()*.048,1.2,5.2)+2.0/panelScale;
                painter.setPen(Qt::black);
                for(const auto& direction:directions)layout.draw(&painter,position+direction*radius);
            }else if(style==QLatin1String("shadow")){
                const double distance=std::sqrt(2.0)*std::max(1,qRound(font.pixelSize()*.04));
                const QPointF step(distance*.5, distance*std::sqrt(3.0)*.5);
                // Two shadow samples add up to 204/255 on the RGBA overlay.
                painter.setCompositionMode(QPainter::CompositionMode_Plus);
                painter.setPen(QColor(0,0,0,60));
                layout.draw(&painter,position+step);
                painter.setPen(QColor(0,0,0,144));
                layout.draw(&painter,position+step*2);
                painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            }
            painter.setPen(color);
            layout.draw(&painter,position);
            y+=lineY;
        };
        for(const auto& value:lines){
            const auto line=value.toMap();
            const auto title=line.value("title").toString();
            if(!title.isEmpty())drawText(title,lineFont(line,true),0);
            const QColor color=line.value("muted").toBool()?QColor(214,218,228):QColor(Qt::white);
            drawText(line.value("text").toString(),lineFont(line),line.value("lyric").toBool()?0:3,color);
            y+=4;
        }
        painter.restore();
    }
    painter.end();
    auto& stack = impl_->engine.subtitleOverlays();
    auto& layer = gameSub ? stack.gameSubHud : stack.subtitles;
    layer.publish(engine::GpuOverlayMailbox::cropPremultiplied(image.constBits(),image.width(),image.height(),
                  size_t(image.bytesPerLine()),engine::OverlayPixelFormat::Rgba8Premultiplied));
}

QObject* QmlPlayerBridge::liveGameCaptions() {
    if (!liveGameCaptions_) {
        auto* captions = new LiveGameCaptions(librariesRoot_, this);
        const auto& snapshot = impl_->snapshot;
        captions->setCapture(snapshot.capture && snapshot.transport == engine::TransportState::Playing, false);
        const auto apply = [this, captions] {
            captions->configure(impl_->prefs.value(QStringLiteral("gameSpeechModel")).toInt(), i18n::current());
        };
        apply();
        connect(this, &QmlPlayerBridge::preferencesChanged, captions, apply);
        liveGameCaptions_ = captions;
    }
    return liveGameCaptions_;
}

void QmlPlayerBridge::clearSubtitleOverlay(bool gameSub) {
    if (gameSub && gameSubHudRenderer_) static_cast<GameSubHudRenderer*>(gameSubHudRenderer_)->stop();
    auto& stack = impl_->engine.subtitleOverlays();
    (gameSub ? stack.gameSubHud : stack.subtitles).publish({});
}

QString QmlPlayerBridge::formatMarkdown(const QString& markdown, const QFont& font) const {
    if (markdown.isEmpty()) return {};
    QTextDocument document;
    document.setDefaultFont(font);
    document.setMarkdown(markdown);
    // Qt gives Markdown code spans and blocks the platform's fixed font.
    const auto families = font.families();
    QList<std::pair<int, int>> alternateRuns;
    for (auto block = document.begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const auto run = it.fragment();
            const auto runFamilies = run.charFormat().fontFamilies().toStringList();
            if (!runFamilies.isEmpty() && runFamilies != families)
                alternateRuns.push_back({run.position(), run.length()});
        }
    }
    QTextCursor cursor(&document);
    QTextCharFormat uiStyle;
    uiStyle.setFontFamilies(families);
    uiStyle.setFontFixedPitch(false);
    for (const auto& [start, length] : alternateRuns) {
        cursor.setPosition(start);
        cursor.setPosition(start + length, QTextCursor::KeepAnchor);
        cursor.mergeCharFormat(uiStyle);
    }
    QString html = document.toHtml();
    const auto styleEnd = html.indexOf(QStringLiteral("</style>"));
    if (styleEnd >= 0)
        html.insert(styleEnd, QStringLiteral("pre { font-family: '%1'; }\n").arg(font.family()));
    return html;
}

namespace {bool prepareStartupPreset(const engine::PresetEntry& entry, engine::ChainSession& session,
                          engine::EnhancementSettings& settings, QString& error) {
    if (!session.select(entry.kind)) {
        error = QObject::tr("默认预设的编辑模式无效");
        return false;
    }
    auto& configuration = session.configurations[size_t(entry.kind)];
    configuration.apply(settings);
    if (entry.kind == engine::ChainMode::List) {
        auto chain = configuration.chain;
        const auto result = engine::PresetLibrary::applyToChain(entry, chain, settings);
        if (!result.accepted) { error = uiText(result.message); return false; }
        configuration = engine::ChainConfiguration::capture(chain, settings);
    } else {
        engine::NodeEditorDocument document;
        if (configuration.editor) document = *configuration.editor;
        else {
            document.nodes = configuration.chain;
            const auto result = document.layout.initialize(document.nodes);
            if (!result.accepted) { error = uiText(result.message); return false; }
        }
        if (!document.globals)
            document.globals = static_cast<const engine::ChainGlobalSettings&>(configuration);
        auto draftSettings = settings;
        const auto result = engine::PresetLibrary::applyToEditor(entry, document, draftSettings);
        if (!result.accepted) { error = uiText(result.message); return false; }
        auto runtime = configuration.chain;
        const auto projected = document.layout.project(document.nodes, runtime);
        if (!projected.accepted) {
            uint32_t end = document.layout.inputNext;
            while (end > engine::NodeGraphLayout::Output)
                end = document.layout.next[size_t(document.layout.indexOf(document.nodes, end))];
            if (end != engine::NodeGraphLayout::Input) { error = uiText(projected.message); return false; }
            runtime = configuration.chain;
        } else {
            document.globals->apply(settings);
            engine::fromChain(runtime, settings);
        }
        settings.audioSync = draftSettings.audioSync;
        settings.audioOffsetMs = draftSettings.audioOffsetMs;
        settings.content = draftSettings.content;
        configuration = engine::ChainConfiguration::capture(runtime, settings);
        configuration.editor = std::make_shared<engine::NodeEditorDocument>(std::move(document));
    }
    if (!session.valid() || !settings.validate().empty()) {
        error = QObject::tr("默认预设参数无效，已保留恢复会话");
        return false;
    }
    return true;
}
} // namespace
QmlPlayerBridge::QmlPlayerBridge(engine::EngineController& engine, std::filesystem::path dataDirectory,
                                QObject* parent, std::filesystem::path downloadRoot, std::filesystem::path libraries)
    : QObject(parent), impl_(std::make_unique<Impl>(engine, std::move(dataDirectory))),
      downloadRoot_(QString::fromStdWString((downloadRoot.empty() ? impl_->dataDir : downloadRoot).wstring())),
      librariesRoot_(QString::fromStdWString((libraries.empty() ? impl_->dataDir : libraries).wstring())) {
    connect(this,&QmlPlayerBridge::mediaOpenRequested,this,[this]{
        endExclusionMove(false);impl_->exclusionSelected=-1;beginProtectionDraw(QString{});
        emit protectionChanged();
    });
    auto* vrrProfile = new NvidiaVrrProfileController(impl_->dataDir, this);
    nvidiaVrrProfile_ = vrrProfile;
    gameCover_ = new GameCover(QString::fromStdWString((impl_->dataDir / L"game-covers").wstring()), version(), this);
    connect(vrrProfile, &NvidiaVrrProfileController::notice, this, &QmlPlayerBridge::notice);
    connect(this, &QmlPlayerBridge::preferencesChanged, vrrProfile, &NvidiaVrrProfileController::changed);
    // FrameDoubler test (update popup): FRAMEDOUBLER_TEST_VERSION checks as if this were an older version.
    auto* checker = new UpdateChecker(qEnvironmentVariableIsSet("FRAMEDOUBLER_TEST_VERSION")
        ? qEnvironmentVariable("FRAMEDOUBLER_TEST_VERSION") : version(), this);
    updates_ = checker;
    checker->appUpdate()->setWorkPendingCheck([this] { return exitWorkPending(); });
    connect(checker, &UpdateChecker::notice, this, &QmlPlayerBridge::notice);
    // The compute GPU decides which effects exist, so it is settled before
    // anything below samples the capabilities or restores the saved chain.
    impl_->loadPrefs();
    auto* seasonTimer = new QTimer(this);
    seasonTimer->setSingleShot(true);
    seasonTimer->setTimerType(Qt::PreciseTimer);
    qint64 clockOffset = 0;
    if (qEnvironmentVariableIsSet("FRAMEDOUBLER_TEST_INSTANCE_ROOT")) {
        const auto start = QDateTime::fromString(qEnvironmentVariable("FRAMEDOUBLER_TEST_THEME_UTC"), Qt::ISODate);
        if (start.isValid()) clockOffset = QDateTime::currentDateTimeUtc().msecsTo(start);
    }
    const auto refreshSeason = [this, seasonTimer, clockOffset] {
        const auto kst = QDateTime::currentDateTimeUtc().addMSecs(clockOffset).addSecs(9 * 3600);
        const auto date = kst.date();
        const auto next = date >= QDate(2027, 1, 1) ? QStringLiteral("redSheep")
                        : date >= QDate(2026, 12, 1) && date <= QDate(2026, 12, 25) ? QStringLiteral("xmas")
                        : QString{};
        if (next != seasonalPalette_) {
            seasonalPalette_ = next;
            emit seasonalPaletteChanged();
        }
        // Recheck the wall clock after sleep and at the exact KST midnight.
        if (date < QDate(2027, 1, 1))
            seasonTimer->start(std::min(60000, 86400000 - kst.time().msecsSinceStartOfDay()));
    };
    connect(seasonTimer, &QTimer::timeout, this, refreshSeason);
    if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, refreshSeason);
    refreshSeason();
    QTimer::singleShot(0, this, [this] {
        auto* assets = static_cast<GameSubAssets*>(gameSubAssets());
        connect(assets, &GameSubAssets::translationAvailable, this, [this](const QString& version) {
            emit notice(QStringLiteral("GTA 6 · ") + tr("번역 업데이트") + QStringLiteral(" · ") + version +
                        QStringLiteral("  →  ") + tr("설정") + QStringLiteral(" · ") + tr("자막 강화"), false);
        });
        if (assets->ready()) QTimer::singleShot(6500, assets, &GameSubAssets::checkTranslationsOnce);
    });
    impl_->lastAppliedPresetName=wideOf(impl_->prefString("lastAppliedPresetName"));
    if (!impl_->lastAppliedPresetName.empty()) {
        impl_->compareMode = std::clamp(impl_->prefInt("presetCompareMode", 0), 0, 2);
        impl_->compareBase = impl_->prefBool("presetCompareBase", false);
        impl_->compareSplit = std::clamp(impl_->prefs.value("presetCompareSplit", 0.5).toDouble(), 0.0, 1.0);
        impl_->engine.comparison(impl_->compareMode, impl_->compareBase, float(impl_->compareSplit));
    }
    impl_->engine.setCaptureAudioMonitoring(impl_->prefBool("captureAudioMonitor",true));
    impl_->engine.setCaptureSubtitles(impl_->prefBool("captureSubtitles",true));
    // Keep main's established key; also read the PR's key for users of its build.
    // Missing/invalid settings stay at unity, never an automatic boost.
    bool volumeOk=false;
    const auto saved=impl_->prefs.value(impl_->prefs.contains(QStringLiteral("volume"))?QStringLiteral("volume"):QStringLiteral("audioVolume")).toDouble(&volumeOk);
    const float gain=volumeOk&&std::isfinite(saved)&&saved>=0&&saved<=sink::kMaxAudioGain?float(saved):1.0f;
    const bool mute=impl_->prefBool("audioMuted",false);
    impl_->engine.setVolume(gain,mute);impl_->snapshot.volume=gain;impl_->snapshot.muted=mute;
    framedoubler::log::info("ui-prefs",std::format("volume restored={:.3f} muted={}",gain,mute));
    logShortcuts();
    syncReplay();
    impl_->enumerateGpuAdapters();
    impl_->resolveGpuMonitor();
    impl_->applyComputeGpu();
    connect(this, &QmlPlayerBridge::playerStateChanged, this, &QmlPlayerBridge::snapshotChanged);
    connect(this, &QmlPlayerBridge::playerStateChanged, this, &QmlPlayerBridge::audioMetersChanged);
    connect(this,&QmlPlayerBridge::playerStateChanged,this,
        [this,ceiling=fgMaxMultiplier(),text=fgProviderText()]() mutable {
            const auto nextCeiling=fgMaxMultiplier();const auto nextText=fgProviderText();
            if(nextCeiling==ceiling&&nextText==text)return;
            ceiling=nextCeiling;text=nextText;emit fgChoicesChanged();
        });
    connect(this,&QmlPlayerBridge::settingsChanged,this,&QmlPlayerBridge::fgChoicesChanged);
    connect(this,&QmlPlayerBridge::settingsChanged,this,&QmlPlayerBridge::currentPresetNameChanged);
    connect(this,&QmlPlayerBridge::chainChanged,this,&QmlPlayerBridge::currentPresetNameChanged);
    connect(this,&QmlPlayerBridge::presetsChanged,this,&QmlPlayerBridge::currentPresetNameChanged);
    connect(this,&QmlPlayerBridge::preferencesChanged,this,&QmlPlayerBridge::currentPresetNameChanged);
    connect(this,&QmlPlayerBridge::compareChanged,this,&QmlPlayerBridge::currentPresetNameChanged);
    connect(this,&QmlPlayerBridge::currentPresetNameChanged,this,[this] {
        impl_->engine.setReplayGameTag(captureGameTag().toStdWString());
    });
    auto* capabilityTimer=new QTimer(this);
    connect(capabilityTimer,&QTimer::timeout,this,[this,reported=currentEffectCapabilities(),priorityRevision=uint64_t(-1)]() mutable {
        if(gfx::gpuPriorityStatus().state==gfx::GpuPriorityState::Pending)gfx::applyRequestedGpuPriority();
        const auto priority=gfx::gpuPriorityStatus();
        if(priority.revision!=priorityRevision){priorityRevision=priority.revision;emit preferencesChanged();}
        const auto next=currentEffectCapabilities(true);
        // An action may have refreshed the cache before this tick. Compare with
        // the last reported map so that QML still learns about that change.
        if(next==reported)return;
        reported=next;emit effectCapabilitiesChanged();emit fgChoicesChanged();
    });
    capabilityTimer->start(2000);
    applyPreference(QStringLiteral("gpuPriority"));
    updateLiveCompanionCompat();
    applyPreference(QStringLiteral("prewarmEnhancement"));
    impl_->engine.setFullscreenMemoryProtection(impl_->prefBool("fullscreenMemoryProtection",false));
    applyPreference(QStringLiteral("fullscreenFrameStats"));
    connect(&impl_->exportQueue,&QmlExportQueueModel::changed,this,&QmlPlayerBridge::exportChanged);
    connect(this, &QmlPlayerBridge::exportChanged, this, &QmlPlayerBridge::exportProgressChanged);
    loadExportRestore();
    impl_->captureClipPreviewPool.setMaxThreadCount(1);
    impl_->exportSaveTimer=new QTimer(this);impl_->exportSaveTimer->setSingleShot(true);impl_->exportSaveTimer->setInterval(500);
    connect(impl_->exportSaveTimer,&QTimer::timeout,this,&QmlPlayerBridge::saveExportQueue);
    connect(this, &QmlPlayerBridge::exportChanged, this, [this] {
        if (!impl_->exportSaveTimer->isActive()) impl_->exportSaveTimer->start();
    });
    connect(&impl_->exportQueue,&QmlExportQueueModel::changed,this,[this]{
        const QString previewed=impl_->filePreview.path();if(previewed.isEmpty())return;
        const auto& queue = impl_->exportQueue.queue();
        const auto* selected = queue.find(impl_->exportQueue.selectedId());
        if (selected && selected->state != engine::ExportItemState::Missing && utf8Of(selected->input) == previewed) return;
        impl_->filePreview.close();
    });
    if (qApp) qApp->installEventFilter(this);
    impl_->displayEventFilter.changed = &impl_->displayChanged;
    if (qApp) qApp->installNativeEventFilter(&impl_->displayEventFilter);
    // Before anything opens: the renderer reads the output choice at start().
    applyPreference(QStringLiteral("language"));
    applyPreference(QStringLiteral("fdCrosshairHold"));
    applyPreference(QStringLiteral("fdAmbientFill"));
    applyPreference(QStringLiteral("soundPreset"));
    applyPreference(QStringLiteral("micGainDb"));
    applyPreference(QStringLiteral("fdShapeShadows"));
    applyPreference(QStringLiteral("audioDevice"));
    applyPreference(QStringLiteral("audioForceStereo"));
    applyPreference(QStringLiteral("magewellLowLatency"));
    const bool presetsLoaded = impl_->facade.importLegacyStores();
    const auto presetNotice = uiText(impl_->facade.error());
    if (!presetNotice.isEmpty())
        QTimer::singleShot(0, this, [this, presetNotice, presetsLoaded] { emit notice(presetNotice, !presetsLoaded); });
    // Recent files, the last capture session and the shell preferences are saved
    // on every change; without this load they were written but never read back,
    // so every restart came up with an empty history. A damaged file is logged
    // and the defaults stand.
    if (!impl_->facade.loadPreferences())
        framedoubler::log::error("ui", "preferences not loaded: " + utf8Of(impl_->facade.error()).toStdString());
    auto restored = impl_->session;
    QString restoreError;
    bool haveSavedSession = false;
    if (!impl_->facade.loadChainSession(restored, haveSavedSession)) {
        restoreError = uiText(impl_->facade.error());
    } else {
        const auto migrationNotice = uiText(impl_->facade.error());
        if (!migrationNotice.isEmpty())
            QTimer::singleShot(0, this, [this, migrationNotice] { emit notice(migrationNotice, false); });
        const auto savedConfiguration = restored;
        if (!haveSavedSession) {
            if (effectAvailability(QStringLiteral("srNative")).value("available").toBool())
                restored.configurations[size_t(restored.active)].videoSrQuality = engine::kDefaultVideoSrDeblurQuality;
            else
                impl_->srDefaultPending = true;
        }
        QStringList disabled;
        for (auto& configuration : restored.configurations) {
            const auto reason = disableUnavailableEffects(configuration);
            if (!reason.isEmpty()) disabled << reason;
        }
        if (!disabled.isEmpty()) {
            const auto message = tr("已关闭当前硬件或包不支持的效果，参数仍保留：") + disabled.join("; ");
            framedoubler::log::warn("effect-availability", message.toStdString());
            QTimer::singleShot(0, this, [this, message] { emit notice(message, false); });
        }
        auto settings = impl_->facade.pendingSettings();
        const auto& configuration = restored.configurations[size_t(restored.active)];
        configuration.apply(settings);
        if (restored.originalHalfRate) settings.content = engine::ContentRate::Capture60To30Original;
        const auto previous = impl_->facade.pendingSettings();
        if (settings.validate().empty() && impl_->facade.applySettings(settings,engine::runtimeOrder(configuration.chain))) {
            impl_->session = restored;
            // Persist a repaired backend as well as the active mode. Otherwise
            // every restart reloads the unavailable DLSS value again.
            impl_->savedSession = savedConfiguration;
            impl_->restoreConfiguration(configuration);
            impl_->options = engine::PlayerOptions::from(settings,engine::runtimeOrder(impl_->activeRuntime()),&impl_->options);
            impl_->revalidate();
        } else {
            impl_->facade.setPending(previous);
            restoreError = tr("模式会话未被引擎接受，保留初始状态");
        }
    }
    // Custom: the Dolby Vision follow is a viewing preference rather than part of
    // the grade, so it is stored in the shell preferences and re-applied here -
    // after the restored session has reached the engine, so it wins over a value
    // the session round trip never carried.
    if (impl_->prefBool("doviFollow", false) && !settings().doviFollow) {
        auto followed = settings();
        followed.doviFollow = true;
        commitHdrTuning(std::move(followed));
    }
    // The P7 composite is its own preference. It used to be restored inside the
    // doviFollow branch above, so a profile without that flag could never turn it
    // on no matter what the preferences said.
    if (impl_->prefBool("doviP7Compose", false) && !settings().doviP7Compose) {
        auto composed = settings();
        composed.doviP7Compose = true;
        commitHdrTuning(std::move(composed));
    }
    bool defaultFlowApplied = false;
    std::optional<engine::PresetVideoOutput> defaultVideoOutput;
    if (!restoreError.isEmpty()) {
        framedoubler::log::error("ui-session", restoreError.toStdString());
        QTimer::singleShot(0, this, [this, restoreError] { emit notice(restoreError, true); });
    } else if (presetsLoaded) {
        const auto defaultIndex = impl_->facade.presets().defaultIndex();
        if (defaultIndex) {
            const auto before = impl_->currentSession();
            auto candidate = before;
            auto settings = impl_->facade.pendingSettings();
            QString error;
            const auto& entry = impl_->facade.presets().entries()[*defaultIndex];
            if (!prepareStartupPreset(entry, candidate, settings, error)) {
                framedoubler::log::error("ui-preset", error.toStdString());
            } else {
                auto& configuration = candidate.configurations[size_t(candidate.active)];
                const auto disabled = disableUnavailableEffects(configuration);
                configuration.apply(settings);
                if (!disabled.isEmpty()) framedoubler::log::warn("effect-availability", "default preset disabled: " + disabled.toStdString());
            if (!impl_->facade.applySettings(settings,
                                                    engine::runtimeOrder(candidate.configurations[size_t(candidate.active)].chain))) {
                error = tr("引擎未接受默认预设，已保留恢复会话");
            } else {
                if (entry.contents & engine::presetContentMask(engine::PresetContent::Chain))
                    impl_->srDefaultPending = false;
                candidate.originalHalfRate = settings.content == engine::ContentRate::Capture60To30Original;
                impl_->session = candidate;
                impl_->restoreConfiguration(candidate.configurations[size_t(candidate.active)]);
                impl_->revalidate();
                impl_->options = engine::PlayerOptions::from(settings, engine::runtimeOrder(impl_->activeRuntime()),&impl_->options);
                defaultFlowApplied = entry.flow.has_value() &&
                    (entry.contents & engine::presetContentMask(engine::PresetContent::Flow));
                restoreProOptions(entry, settings);
                if (entry.contents & engine::presetContentMask(engine::PresetContent::VideoOutput))
                    defaultVideoOutput = entry.videoOutput;
                impl_->rememberAppliedPreset(entry.name);
                if (candidate != before && !impl_->facade.saveChainSession(candidate))
                    error = tr("默认预设已应用，但会话保存失败：") + uiText(impl_->facade.error());
                else impl_->savedSession = candidate;
            }
            }
            if (!error.isEmpty())
                QTimer::singleShot(0, this, [this, error] { emit notice(error, true); });
        }
    }
    connect(this, &QmlPlayerBridge::runtimeInstallChanged, this, [this] {
        if (impl_->srDefaultPending &&
            currentEffectCapabilities(true).value("srNative").toMap().value("available").toBool())
            setVideoSrQuality(engine::kDefaultVideoSrDeblurQuality);
    });
    // These controls are global, outside either effect chain. Restore them
    // from shell preferences after the session; old profiles keep defaults.
    {
        auto s = impl_->facade.pendingSettings();
        const auto& p = impl_->prefs;
        bool changed = false;
        if (p.contains(QStringLiteral("audioSync"))) {
            const int m = p.value(QStringLiteral("audioSync")).toInt();
            if (m >= 0 && m <= 2 && int(s.audioSync) != m) { s.audioSync = static_cast<engine::AudioSyncMode>(m); changed = true; }
        }
        if (p.contains(QStringLiteral("audioOffsetMs"))) {
            const int ms = p.value(QStringLiteral("audioOffsetMs")).toInt();
            if (ms >= -250 && ms <= 250 && s.audioOffsetMs != ms) { s.audioOffsetMs = ms; changed = true; }
        }
        if (p.contains(QStringLiteral("edgeAegis"))) {
            const bool on = p.value(QStringLiteral("edgeAegis")).toBool();
            if (s.fgMotionRefine != on) { s.fgMotionRefine = on; changed = true; }
        }
        if (p.contains(QStringLiteral("dlssgPerformance"))) {
            const bool on = p.value(QStringLiteral("dlssgPerformance")).toBool();
            if (s.dlssgLite != on) { s.dlssgLite = on; changed = true; }
        }
        if (p.contains(QStringLiteral("vfgAutoRegulate"))) {
            const bool on = p.value(QStringLiteral("vfgAutoRegulate")).toBool();
            if (s.vfgAutoRegulate != on) { s.vfgAutoRegulate = on; changed = true; }
        }
        if (p.contains(QStringLiteral("vfgDirectMl"))) {
            const bool on = p.value(QStringLiteral("vfgDirectMl")).toBool();
            if (s.vfgDirectMl != on) { s.vfgDirectMl = on; changed = true; }
        }
        if (p.contains(QStringLiteral("vfgFlowResolution"))) {
            const uint32_t r = uint32_t(std::max(0, p.value(QStringLiteral("vfgFlowResolution")).toInt()));
            if (engine::validVfgFlowResolution(r) && s.vfgFlowResolution != r) { s.vfgFlowResolution = r; changed = true; }
        }
        if (p.contains(QStringLiteral("fgAntiFlicker"))) {
            const bool on = p.value(QStringLiteral("fgAntiFlicker")).toBool();
            if (s.fgAntiFlicker != on) { s.fgAntiFlicker = on; changed = true; }
        }
        // Adaptive multiplier, frame pacing repair and Live HUD Lock (from PushFPS).
        if (p.contains(QStringLiteral("fgAdaptive"))) {
            const bool on = p.value(QStringLiteral("fgAdaptive")).toBool();
            if (s.fgAdaptive != on) { s.fgAdaptive = on; changed = true; }
        }
        if (p.contains(QStringLiteral("pacingRepair"))) {
            const bool on = p.value(QStringLiteral("pacingRepair")).toBool();
            if (s.pacingRepair != on) { s.pacingRepair = on; changed = true; }
        }
        if (p.contains(QStringLiteral("hudLock"))) {
            const bool on = p.value(QStringLiteral("hudLock")).toBool();
            if (s.hudLock != on) { s.hudLock = on; changed = true; }
        }
        const bool average = impl_->prefBool("doviFollowAverage", false);
        if (s.doviFollowAverage != average) { s.doviFollowAverage = average; changed = true; }
        if(restoreHudProtectPreferences(s))changed=true;
        if (!defaultFlowApplied && p.contains(QStringLiteral("contentRate"))) {
            const int rate = p.value(QStringLiteral("contentRate")).toInt();
            if(engine::validContentRate(static_cast<engine::ContentRate>(rate))){
                const auto mode=engine::currentContentRate(static_cast<engine::ContentRate>(rate));
                if(s.content!=mode){s.content=mode;changed=true;}
                if(rate!=int(mode)){
                    impl_->prefs[QStringLiteral("contentRate")]=int(mode);
                    if(!impl_->savePrefs())framedoubler::log::warn("ui-prefs","duplicate-removal mode migration not saved");
                }
            }
        }
        auto restoreHold = [&](const char* key, float& target) {
            if (!p.contains(QLatin1String(key))) return;
            bool ok = false;
            const double value = p.value(QLatin1String(key)).toDouble(&ok);
            if (ok && std::isfinite(value) && value >= 0 && value <= 1 && target != float(value)) {
                target = float(value); changed = true;
            }
        };
        restoreHold("nrHoldStrength", s.nrHoldStrength);
        restoreHold("nrHoldTolerance", s.nrHoldTolerance);
        if (p.contains(QStringLiteral("nrReuse"))) {
            const int value = p.value(QStringLiteral("nrReuse")).toInt();
            const auto mode = static_cast<engine::NrReuseMode>(value);
            if (value >= 0 && engine::validNrReuseMode(mode) && s.nrReuse != mode) { s.nrReuse = mode; changed = true; }
        }
        for(const auto& pair : {std::pair{"captureFlipVertical",&s.captureFlipVertical},std::pair{"captureForceSdr",&s.forceSdrPreview}})
            if(p.contains(QLatin1String(pair.first))){const bool value=p.value(QLatin1String(pair.first)).toBool();changed|=*pair.second!=value;*pair.second=value;}
        if(p.contains("captureAudioIngress")){const int value=p.value("captureAudioIngress").toInt();if(value>=0&&value<=2){changed|=int(s.captureAudio)!=value;s.captureAudio=static_cast<engine::CaptureAudioIngress>(value);}}
        if(p.contains("captureBufferMode")){const int value=p.value("captureBufferMode").toInt();if(value>=0&&value<=2){changed|=int(s.captureBuffer)!=value;s.captureBuffer=static_cast<source::CaptureBufferMode>(value);}}
        if (changed && !impl_->commit(std::move(s))) framedoubler::log::warn("ui-prefs", "saved global controls not accepted");
    }
    // Presentation (低延迟队列 / 显示同步 / 输出上限) and the picture aspect.
    {
        const auto saved = impl_->prefs.value(QStringLiteral("presentation")).toMap();
        auto& pr = impl_->presentation;
        pr.hdrFgCompatibility = impl_->prefBool("hdrFgCompatibility", false);
        if (!saved.isEmpty()) {
            pr.enabled = saved.value(QStringLiteral("lowQueue")).toBool();
            // Before NVIDIA-specific choices, the low queue meant On on NVIDIA.
            const int savedLatency=saved.value(QStringLiteral("nvidiaLowLatency"),pr.enabled&&nvidiaLowLatencyAvailable()?1:0).toInt();
            pr.nvidiaLowLatency=engine::savedNvidiaLowLatency(savedLatency);
            if(savedLatency!=int(pr.nvidiaLowLatency)){
                auto migrated=saved;migrated[QStringLiteral("nvidiaLowLatency")]=int(pr.nvidiaLowLatency);
                impl_->prefs[QStringLiteral("presentation")]=migrated;
                if(!impl_->savePrefs())framedoubler::log::warn("ui-prefs","retired NVIDIA latency mode migration not saved");
            }
            engine::syncNvidiaLowLatencyQueue(pr,nvidiaLowLatencyAvailable());
            pr.display = static_cast<engine::DisplaySync>(std::clamp(saved.value(QStringLiteral("display")).toInt(), 0, 2));
            pr.outputRate = static_cast<engine::OutputRateMode>(std::clamp(saved.value(QStringLiteral("outputRate")).toInt(), 0, 2));
            pr.customFps = std::clamp(saved.value(QStringLiteral("customFps"), 60.0).toDouble(), 1.0, 1000.0);
            pr.variableRefresh = saved.value(QStringLiteral("vrr")).toBool();
        }
        if (defaultVideoOutput) {
            defaultVideoOutput->apply(pr);
            engine::syncNvidiaLowLatencyQueue(pr, nvidiaLowLatencyAvailable());
            applyPresentation();
        } else if (pr.valid()) impl_->engine.requestPresentation(pr);
        impl_->aspectMode = std::clamp(impl_->prefs.value(QStringLiteral("aspect")).toInt(), 0, 6);
    }
    impl_->sessionSaveTimer = new QTimer(this);
    impl_->sessionSaveTimer->setSingleShot(true);
    impl_->sessionSaveTimer->setInterval(300);
    const auto scheduleSave = [this] { impl_->sessionSaveTimer->start(); };
    connect(this, &QmlPlayerBridge::chainChanged, this, scheduleSave);
    connect(this, &QmlPlayerBridge::settingsChanged, this, scheduleSave);
    connect(impl_->sessionSaveTimer, &QTimer::timeout, this, [this] {
        if (!impl_->persistSession()) {
            framedoubler::log::error("ui-session", utf8Of(impl_->facade.error()).toStdString());
            emit notice(tr("当前修改尚未保存：") + uiText(impl_->facade.error()), true);
        }
    });
    // 60 Hz ceiling, and it does nothing at all when the snapshot is unchanged.
    impl_->hdrMemorySaveTimer=new QTimer(this);
    impl_->hdrMemorySaveTimer->setSingleShot(true);impl_->hdrMemorySaveTimer->setInterval(400);
    connect(impl_->hdrMemorySaveTimer,&QTimer::timeout,this,[this]{flushHdrMemory();});
    impl_->preferenceSaveTimer = new QTimer(this);
    impl_->preferenceSaveTimer->setSingleShot(true);
    impl_->preferenceSaveTimer->setInterval(300);
    impl_->preferenceSaveTimer->setTimerType(Qt::PreciseTimer);
    connect(impl_->preferenceSaveTimer, &QTimer::timeout, this, [this] {
        if (!impl_->savePrefs()) emit notice(tr("偏好保存失败，已保留原设置"), true);
        else framedoubler::log::info("ui-prefs", "saved slider settings");
    });
    impl_->volumeSaveTimer=new QTimer(this);
    impl_->volumeSaveTimer->setSingleShot(true);impl_->volumeSaveTimer->setInterval(500);
    connect(impl_->volumeSaveTimer,&QTimer::timeout,this,[this]{
        if(impl_->savePrefs())framedoubler::log::info("ui-prefs",std::format("volume={:.3f} saved",impl_->prefs.value(QStringLiteral("volume")).toDouble()));
        else framedoubler::log::warn("ui-prefs","volume not saved");
    });
    impl_->cameraTimer = new QTimer(this);
    impl_->cameraTimer->setInterval(500);
    connect(impl_->cameraTimer, &QTimer::timeout, this, &QmlPlayerBridge::pollVirtualCamera);
    pollVirtualCamera();
    impl_->timer = new QTimer(this);
    connect(impl_->timer, &QTimer::timeout, this, [this, timeLeft=engine::RecordingTimeLeft{},
            nextStats=quint64{}, nextMeters=quint64{}]() mutable {
        const bool had = impl_->haveSnapshot;
        const uint64_t before = impl_->publishedRevision;
        const bool wasRunning = impl_->snapshot.running;
        const bool wasImage = impl_->snapshot.image;
        const bool wasCapture = impl_->snapshot.capture;
        const bool wasFailed = impl_->snapshot.failed;
        const bool wasEngineHung = impl_->snapshot.status == engine::kEngineHangStatus;
        const bool wasCaptureDriverWaiting = impl_->snapshot.captureDriverWaitMs != 0;
        const bool wasFullscreenUnsafe = impl_->snapshot.vramFullscreenUnsafe;
        const auto wasTransport = impl_->snapshot.transport;
        const uint64_t wasSession = impl_->snapshot.sessionId;
        const auto oldSourceAspect=sourceAspect();
        const int previousTrack = selectedAudioTrack();
        if(impl_->poll()){emit settingsChanged();emitChainChanged();}
        if (previousTrack != selectedAudioTrack()) emit currentPresetNameChanged();
        if(!impl_->fgNotice.isEmpty())emit warningNotice(std::exchange(impl_->fgNotice,QString()));
        if (wasCapture != isCapture() || wasSession != impl_->snapshot.sessionId)
            impl_->engine.setReplayGameTag(captureGameTag().toStdWString());
        if (gameSub_ && (wasCapture != impl_->snapshot.capture || wasTransport != impl_->snapshot.transport ||
                         wasSession != impl_->snapshot.sessionId)) {
            const auto& s = impl_->snapshot;
            static_cast<GameSubController*>(gameSub_)->setCapture(s.capture && s.transport == engine::TransportState::Playing, s.sessionId);
        }
        if (liveGameCaptions_ && (wasCapture != impl_->snapshot.capture || wasTransport != impl_->snapshot.transport ||
                                 wasSession != impl_->snapshot.sessionId)) {
            const auto& s = impl_->snapshot;
            static_cast<LiveGameCaptions*>(liveGameCaptions_)->setCapture(
                s.capture && s.transport == engine::TransportState::Playing, wasSession != s.sessionId);
        }
        if(wasSession!=impl_->snapshot.sessionId||oldSourceAspect!=sourceAspect())emit compareChanged();
        // Live recording state: the recorder owns the files, this side shows them.
        {
            const auto live=impl_->engine.recordingSnapshot();
            // The recorder can be armed before the encoder starts writing video.
            if (live.active && !live.failed && live.fileSeconds > 0 &&
                live.started != impl_->recordingStartedNotified) {
                impl_->recordingStartedNotified = live.started;
                emit notice(tr("녹화를 시작했습니다."), false);
            }
            QVariantMap state;
            state["active"]=live.active;
            state["failed"]=live.failed;
            state["finishing"]=live.finishing;
            state["writing"]=live.fileSeconds>0;
            state["stoppedForDiskSpace"]=live.stoppedForDiskSpace;
            state["remainingSeconds"]=live.active
                ?double(timeLeft.update(live.started,live.seconds,live.usableDiskBytes,live.diskBytesPerSecond)):-1.0;
            state["path"]=QString::fromStdWString(live.path);
            state["savedPath"]=QString::fromStdWString(live.savedPath);
            state["saved"]=qulonglong(live.saved);
            state["error"]=live.error.empty()?QString():uiText(live.error);
            state["note"]=live.note.empty()?QString():uiText(live.note);
            state["encoder"]=uiText(live.encoder);
            state["frames"]=QVariant::fromValue(qulonglong(live.frames));
            state["dropped"]=QVariant::fromValue(qulonglong(live.dropped));
            state["seconds"]=live.seconds;
            state["files"]=int(live.files);
            state["audio"]=live.audio;
            state["microphone"]=live.microphone;
            if(state!=impl_->recordingState){
                const auto previous=impl_->recordingState;
                impl_->recordingState=state;
                emit recordingChanged();
                // One notice per event: a failure, a finished file, a new file.
                const QString error=state.value("error").toString(),note=state.value("note").toString();
                if(live.failed&&!error.isEmpty()&&error!=previous.value("error").toString())emit notice(error,true);
                if(live.stoppedForDiskSpace&&!previous.value("stoppedForDiskSpace").toBool()&&!note.isEmpty())
                    emit notice(note,true);
                if(live.saved!=impl_->recordingSaved){
                    impl_->recordingSaved=live.saved;
                    if(!live.stoppedForDiskSpace&&!note.isEmpty())emit notice(note,false);
                }else if(live.active&&!note.isEmpty()&&note!=previous.value("note").toString())emit notice(note,false);
            }
        }
        pollReplay();
        {
            // One notice per microphone failure, whichever recorder listens.
            const bool listening=impl_->recordingState.value("microphone").toBool()||impl_->replayState.value("microphone").toBool();
            const auto mic=listening?engine::microphoneStatus():engine::MicrophoneStatus{};
            const QString reason=listening&&!mic.open&&!mic.error.empty()?uiText(mic.error):QString();
            if(reason!=impl_->microphoneNotice){impl_->microphoneNotice=reason;if(!reason.isEmpty())emit notice(tr("麦克风：%1").arg(reason),true);}
            if(impl_->microphoneCheckHolders>0)syncMicrophoneCheck();
        }
  // Custom: a display change re-applies that device's HDR curve. The id check is
  // a few Win32 calls, so this is safe on the polling path.
  syncHdrDisplayProfile();
  syncHdrTitleProfile();
        if (impl_->snapshot.vramRunawayMiB && (impl_->vramNoticeSession != impl_->snapshot.sessionId ||
            (!wasFullscreenUnsafe && impl_->snapshot.vramFullscreenUnsafe))) {
            impl_->vramNoticeSession = impl_->snapshot.sessionId;
            if (impl_->snapshot.vramFullscreenUnsafe)
                emit notice(tr("全屏期间显存持续增长了 %1 GB，已退出全屏保护播放；当前会话使用窗口播放。增强设置保留。"
                               "原因尚未确认，可开启设置中的 OBS 游戏采集兼容、重启后测试全屏。")
                                .arg(impl_->snapshot.vramRunawayMiB / 1024.0, 0, 'f', 1), true);
            else emit notice(tr("显存在设置未变时增加了 %1 GB，正在尝试回收；回收结果见诊断日志。原因尚未确认。")
                                 .arg(impl_->snapshot.vramRunawayMiB / 1024.0, 0, 'f', 1), true);
        }
        const auto& displayed = impl_->snapshot;
        if (displayed.running && !displayed.image && displayed.tearingHint != engine::TearingHint::None
            && displayed.sessionId != impl_->tearingNoticeSession) {
            impl_->tearingNoticeSession = displayed.sessionId;
            emit warningNotice(displayed.tearingHint == engine::TearingHint::Nvidia
                ? tr("检测到可能导致画面撕裂的送显时序。如果看到了撕裂，请在 NVIDIA 控制面板的程序设置中，将 framedoubler_qml_ui.exe 的垂直同步设为“使用 3D 应用程序设置”。")
                : tr("检测到可能导致画面撕裂的送显时序。如果看到了撕裂，请检查显卡驱动中的垂直同步设置。"));
        }
        updateMaskOverlay();
        pollScreenshot();
        tickCapture();
        // Geometry uses the source DAR and the same transform as mouse/compare.
        if (impl_->snapshot.running && impl_->videoWindow) {
            const bool fresh = impl_->aspectSession != impl_->snapshot.sessionId;
            impl_->aspectSession = impl_->snapshot.sessionId;
            applyAspect(fresh);
        }
        {
            const auto& s = impl_->snapshot;
            if (impl_->resumeSession && s.sessionId == impl_->resumeSession && s.running && s.duration > 0) {
                const double at = impl_->resumeAt;
                impl_->resumeSession = 0;
                if (at >= 0.5 && at < s.duration - 0.5) {
                    seekTo(at);
                    framedoubler::log::info("ui-resume", std::format("resumed at {:.1f}s", at));
                    emit notice(tr("已从上次位置 %1 继续").arg(formatTime(at)), false);
                }
            }
            if (++impl_->positionTicks >= 120) {
                impl_->positionTicks = 0; rememberPosition(false);
                if(s.running&&!s.capture&&!s.image&&s.sourceWidth>=64&&s.sourceHeight>=64&&s.sourceWidth<=3840&&s.sourceHeight<=2160){
                    const QVariantMap extent{{"width",s.sourceWidth},{"height",s.sourceHeight}};
                    if(impl_->prefs.value(QStringLiteral("lastSourceExtent")).toMap()!=extent){
                        impl_->prefs[QStringLiteral("lastSourceExtent")]=extent;
                        if(!impl_->savePrefs())framedoubler::log::warn("ui-prefs","last source extent not saved");
                    }
                }
            }
        }
        // Status light: 1.4.4 sampled its dashboard history every 250 ms.
        if (++impl_->historyTicks >= 16) {
            impl_->historyTicks = 0;
            updateRunStatus();
        }
        // The renderer reopens on its own thread (device change, fallback); pick
        // up what it opened about twice a second.
        if (++impl_->audioPollTicks >= 30) {
            impl_->audioPollTicks = 0;
            const auto hdmi = impl_->engine.hdmiBitstream().state();
            if (impl_->hdmiState != hdmi) {
                impl_->hdmiState = hdmi;
                emit audioDevicesChanged();
            }
            const auto active = sink::activeRenderEndpoint();
            if (active.valid != impl_->audioActive.valid || active.id != impl_->audioActive.id ||
                active.fallback != impl_->audioActive.fallback || active.channels != impl_->audioActive.channels ||
                active.downmix != impl_->audioActive.downmix) {
                const bool fellBack = active.fallback && !impl_->audioActive.fallback;
                impl_->audioActive = active;
                emit audioDevicesChanged();
                if (fellBack) emit notice(tr("所选音频设备不可用，已切到系统默认设备"), true);
            }
        }
        if (!had || impl_->publishedRevision != before) {
            const auto& s = impl_->snapshot;
            if (!had || wasSession != s.sessionId || wasTransport != s.transport ||
                wasRunning != s.running || wasImage != s.image || wasFailed != s.failed)
                framedoubler::log::info("qml-window", std::format(
                    "source-state session={} transport={} running={} image={} failed={} opening={} revision={}",
                    s.sessionId, int(s.transport), s.running, s.image, s.failed,
                    impl_->openingSource, impl_->publishedRevision));
            impl_->power.update(s.running && !s.failed && !s.image && s.transport == engine::TransportState::Playing);
            // Custom (format badge): announce the source format once per session,
            // when the picture actually starts. `frames > 0` matters: the transport
            // flips to Playing when the source opens, which is before the first
            // frame carried its dynamic metadata, so announcing there would say
            // "SDR" for an HDR Vivid or HDR10+ stream.
            if (s.transport == engine::TransportState::Playing && !s.image && !s.failed &&
                s.frames > 0 && !s.sourceHdrLabel.empty() &&
                (impl_->formatBadgeSession != s.sessionId || impl_->formatBadgeLabel != s.sourceHdrLabel))
                showFormatBadge(s);
            if (had && !wasFailed && s.failed && !s.capture &&
                impl_->prefString("decode") == QLatin1String("hardware"))
                emit notice(tr("已设为“强制硬解”，这个文件无法用硬件解码打开；可在 设置 → 播放 改回“自动”"), true);
            // A live source that fails says why, and the user is taken back to the
            // start page: the reason used to land only in the (closed) PS5 panel,
            // leaving a black cinema strip that looked like a minimised window.
            if (had && !wasFailed && s.failed && s.capture) {
                const QString why = framedoubler::ui::i18n::text(s.status);
                framedoubler::log::warn("ui-live-failed", std::format("status={}", utf8Of(s.status).toStdString()));
                QString text = why.isEmpty() ? tr("采集没有开始") : why;
                // The interface itself may be gone with the device (Qt loses it too), so
                // the hint is also left for the next start.
                const QString injected = utf8Of(gfx::riskyInjections());
                if (const QString advice = injectionAdvice(injected); !advice.isEmpty()) {
                    text += QStringLiteral("；") + advice;
                    QFile marker(lastFailurePath());
                    if (marker.open(QIODevice::WriteOnly)) marker.write((QStringLiteral("device\n") + injected + QStringLiteral("\n")).toUtf8());
                }
                const auto now = std::chrono::steady_clock::now();
                const bool reconnect = s.gpuFailed && impl_->liveKind == QLatin1String("capture") &&
                    (impl_->gpuReconnectLast == std::chrono::steady_clock::time_point{} || now - impl_->gpuReconnectLast > std::chrono::minutes(10));
                if (s.gpuFailed) framedoubler::log::warn("gpu-reconnect", std::format("session={} kind={} automatic={}", s.sessionId, impl_->liveKind.toStdString(), reconnect));
                if (reconnect) { impl_->gpuReconnectSession = s.sessionId; impl_->gpuReconnectDue = {}; text += QStringLiteral("；") + tr("将自动重新连接采集卡一次"); }
                emit notice(text, true);
                if (!reconnect && impl_->currentPage == QLatin1String("min")) emit navigate(QStringLiteral("home"));
            }
            // Engine watchdog (field logs(15)): a frozen picture says why, once.
            if (had && !wasCaptureDriverWaiting && s.captureDriverWaitMs) emit notice(statusText(), true);
            if (had && !wasEngineHung && s.status == engine::kEngineHangStatus) emit notice(uiText(s.status), true);
            // Network sources (#48): a recovered connection and now-and-then loss summaries.
            if (s.sessionId != impl_->netNoticeSession) {
                impl_->netNoticeSession = s.sessionId;
                impl_->netLossReported = 0;
                impl_->netReconnectsReported = 0;
                impl_->netLossNoticeAt = {};
            }
            if (s.network.active) {
                const auto now = std::chrono::steady_clock::now();
                if (s.network.reconnects > impl_->netReconnectsReported) {
                    impl_->netReconnectsReported = s.network.reconnects;
                    emit notice(tr("网络已重新连接，继续播放"), false);
                }
                const uint64_t lost = std::max(s.network.corruptPackets, s.network.corruptFrames);
                if (lost > impl_->netLossReported &&
                    (impl_->netLossNoticeAt == std::chrono::steady_clock::time_point{} ||
                     now - impl_->netLossNoticeAt >= std::chrono::seconds(20))) {
                    emit notice(tr("检测到网络丢包，已自动跳过 %1 处").arg(qulonglong(lost - impl_->netLossReported)), false);
                    impl_->netLossReported = lost;
                    impl_->netLossNoticeAt = now;
                }
            }
            maybeApplyFgAutoMultiplier();
            if (impl_->stateChanged || !s.capture || !s.running) {
                emit playerStateChanged();
            } else {
                const auto now = GetTickCount64();
                if (now >= nextStats) {
                    nextStats = now + 100;
                    emit snapshotChanged();
                }
                if (now >= nextMeters) {
                    nextMeters = now + 40;
                    emit audioMetersChanged();
                }
            }
        }
        // The reconnect waits for the failed session's teardown (the GPU reset can hold it for
        // seconds) and is dropped if anything else was opened meanwhile.
        if (impl_->gpuReconnectSession) {
            const auto& s = impl_->snapshot;
            const auto now = std::chrono::steady_clock::now();
            if (s.sessionId != impl_->gpuReconnectSession || impl_->openingSource) {
                framedoubler::log::info("gpu-reconnect", "cancelled: another source was opened");
                impl_->gpuReconnectSession = 0;
            } else if (!s.running) {
                if (impl_->gpuReconnectDue == std::chrono::steady_clock::time_point{}) impl_->gpuReconnectDue = now + std::chrono::seconds(3);
                else if (now >= impl_->gpuReconnectDue) {
                    impl_->gpuReconnectSession = 0; impl_->gpuReconnectLast = now;
                    framedoubler::log::warn("gpu-reconnect", "reconnecting the capture card after the GPU failure");
                    emit notice(tr("GPU 已重置，正在自动重新连接采集卡"), false);
                    resumeCaptureSession();
                }
            }
        }
        // An export in flight needs its own poll; it is a separate job and its
        // snapshot is not part of the player snapshot.
        if (impl_->exportQueue.queue().needsTick()) pollExport();
        if (impl_->exiting && !exitWorkPending()) finishApplicationExit();
        applyPlayPriority();
    });
    impl_->timer->start(16);
    startGpuSampler();
    // Overlays that hook presentation get injected into this process when a D3D device
    // appears (Qt's at start, the engine's at open); see gfx/PresentationHooks.h for what
    // they broke in the field. Log each once (every 2 s for two minutes, then every 10 s).
    auto* hookTimer = new QTimer(this);
    connect(hookTimer, &QTimer::timeout, this, [this, hookTimer, started = GetTickCount64()] {
        struct Seen { const wchar_t* module; const char* product; };
        static const Seen others[] = {
            {L"graphics-hook64.dll", "OBS game capture"}, {L"DiscordHook64.dll", "Discord overlay"},
            {L"gameoverlayrenderer64.dll", "Steam overlay"}, {L"nvspcap64.dll", "NVIDIA overlay / instant replay"},
            {L"ow-graphics-hook64.dll", "Overwolf overlay"},
        };
        static bool loggedOthers[std::size(others)]{};
        for (size_t k = 0; k < std::size(others); ++k)
            if (!loggedOthers[k] && GetModuleHandleW(others[k].module)) {
                loggedOthers[k] = true;
                framedoubler::log::info("overlay-hooks", std::format("{} is injected into this process", others[k].product));
            }
        // RivaTuner / GamePP are only logged. The XeSS guard that switched frame generation
        // away from XeSS while they were injected was removed on request (2026-10-02): the
        // interface now draws with Direct3D 12 like 1.4.4's process, which is what they
        // coexisted with.
        static bool handled = false;
        if (const auto* hook = gfx::injectedPresentationHook(); hook && !handled) {
            handled = true;
            framedoubler::log::warn("overlay-hooks", std::format("{} is injected into this process ({})",
                hook->product, QString::fromWCharArray(hook->module).toStdString()));
            if (GetModuleHandleW(L"RTSSHooks64.dll")) {
                wchar_t path[32768]{};
                GetModuleFileNameW(GetModuleHandleW(L"RTSSHooks64.dll"), path, DWORD(std::size(path)));
                framedoubler::log::info("overlay-hooks", std::format("RTSS hook module: activeServer={} path={}",
                    gfx::rivaTunerRunning(), QString::fromWCharArray(path).toStdString()));
            }
        }
        // RivaTuner arrived after a start with the interface on the GPU (it was not running
        // then, see main.cpp). Its OSD stays out of this process (RTSSHooksProfileOverride),
        // so nothing breaks; a restart moves the interface to software drawing and puts the
        // OSD on the video.
        static bool rivaTunerLate = false;
        if (!rivaTunerLate && !qApp->property("frameDoublerSoftwareUi").toBool() && !qApp->property("frameDoublerUiRendererForced").toBool()
                && GetModuleHandleW(L"RTSSHooks64.dll") && gfx::rivaTunerRunning()) {
            rivaTunerLate = true;
            const bool automatic = impl_->prefString("overlayCompat") != QLatin1String("off");
            framedoubler::log::warn("overlay-hooks", std::format("RivaTuner injected into a run with a GPU interface; its OSD is off in this process ({})",
                automatic ? "active OSD server: compatibility restart suggested" : "monitoring compatibility off"));
            if (automatic) emit overlayRestartSuggested(QStringLiteral("rtss"));
        }
        // NVIDIA's in-game overlay switched on after a start with the interface on the GPU
        // (main.cpp checks at start). Unlike RTSS it cannot be kept out of this process,
        // and with both swapchains hooked the video and interface threads deadlocked in
        // the field (gfx/PresentationHooks.h); a restart draws the interface in software.
        static bool nvidiaOverlayLate = false;
        if (!nvidiaOverlayLate && !qApp->property("frameDoublerSoftwareUi").toBool() && !qApp->property("frameDoublerUiRendererForced").toBool()
                && !GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_IGNORE_NVIDIA_OVERLAY", nullptr, 0) && gfx::nvidiaOverlayRunning()) {
            nvidiaOverlayLate = true;
            const bool automatic = impl_->prefString("overlayCompat") != QLatin1String("off");
            framedoubler::log::warn("overlay-hooks", std::format("NVIDIA overlay is on in a run with a GPU interface ({})",
                automatic ? "compatibility restart suggested" : "monitoring compatibility off"));
            if (automatic) emit overlayRestartSuggested(QStringLiteral("nvidia"));
        }
        // GamePP (游戏加加) started after FrameDoubler or injected into it: same as NVIDIA's overlay.
        static bool gamePPLate = false;
        if (!gamePPLate && !qApp->property("frameDoublerSoftwareUi").toBool() && !qApp->property("frameDoublerUiRendererForced").toBool()
                && !GetEnvironmentVariableW(L"FRAMEDOUBLER_TEST_IGNORE_GAMEPP", nullptr, 0) && (gfx::gamePPInjected() || gfx::gamePPRunning())) {
            gamePPLate = true;
            const bool automatic = impl_->prefString("overlayCompat") != QLatin1String("off");
            framedoubler::log::warn("overlay-hooks", std::format("GamePP is running or injected in a run with a GPU interface ({})",
                automatic ? "compatibility restart suggested" : "monitoring compatibility off"));
            if (automatic) emit overlayRestartSuggested(QStringLiteral("gamepp"));
        }
        updateLiveCompanionCompat();
        // RivaTuner's default hooking keeps OBS game capture from hooking any Direct3D 12
        // program (2026-10-03, RTSS 7.3.5.28314 + OBS 32.1.2, a bare D3D12 window included;
        // RTSS version corrected against the executable on 2026-10-04); its
        // "Use Microsoft Detours API hooking" option lets both work. Said once, ever.
        static bool obsWithRivaTuner = false;
        if (!obsWithRivaTuner && GetModuleHandleW(L"graphics-hook64.dll") && GetModuleHandleW(L"RTSSHooks64.dll")) {
            obsWithRivaTuner = true;
            framedoubler::log::warn("overlay-hooks", "OBS game capture and RivaTuner are both injected: OBS may not get the picture unless RTSS uses Detours hooking for FrameDoubler");
            if (!impl_->prefs.value(QStringLiteral("obsRivaTunerHintShown")).toBool()) {
                impl_->prefs[QStringLiteral("obsRivaTunerHintShown")] = true;
                (void)impl_->savePrefs();
                emit notice(tr("检测到 OBS 游戏采集和小飞机（RTSS）同时注入 FrameDoubler。两者默认的挂钩方式冲突，OBS 游戏采集可能抓不到画面（任何 D3D12 程序都一样）。"
                               "在 RTSS 里添加 framedoubler_qml_ui.exe，并在它的设置中勾选“Use Microsoft Detours API hooking”；或在 OBS 改用窗口采集（Windows 10 1903+）"), false);
            }
        }
        // Overlays inject when they decide the window is a game, e.g. on entering fullscreen
        // long after start; after the first two minutes look every 10 s instead of every 2 s.
        if (GetTickCount64() - started > 120000 && hookTimer->interval() < 10000) hookTimer->setInterval(10000);
    });
    hookTimer->start(2000);
    // The previous run crashed or lost the GPU with a known-risky component injected:
    // say so once the window is up (the crash handler cannot show anything itself).
    QTimer::singleShot(2500, this, [this] {
        QFile marker(lastFailurePath());
        if (!marker.exists()) return;
        QByteArray raw;
        if (marker.open(QIODevice::ReadOnly)) raw = marker.readAll();
        marker.close();
        marker.remove();
        // The crash handler writes UTF-16 (no allocation in the filter); the bridge UTF-8.
        const QString text = raw.size() > 1 && raw.at(1) == 0
            ? QString::fromUtf16(reinterpret_cast<const char16_t*>(raw.constData()), raw.size() / 2) : QString::fromUtf8(raw);
        const QStringList lines = text.split(QLatin1Char('\n'));
        const QString kind = lines.value(0), modules = lines.value(1);
        QString advice = injectionAdvice(kind + QLatin1Char(',') + modules);
        framedoubler::log::info("overlay-hooks", std::format("previous run: {} injected={}", kind.toStdString(), modules.toStdString()));
        if (advice.isEmpty()) return;
        const QString head = kind.startsWith(QStringLiteral("crash"))
            ? tr("上次 FrameDoubler 异常退出（崩溃在 %1）").arg(kind.mid(6).trimmed())
            : tr("上次采集时显卡设备丢失");
        emit notice(head + QStringLiteral("；") + advice, true);
    });
    resetPartialPresetBaseline();
}

QmlPlayerBridge::~QmlPlayerBridge() {
    delete std::exchange(gameSub_, nullptr);
    delete std::exchange(liveGameCaptions_, nullptr);
    // A Windows HDR this option turned on goes back off before anything closes.
    if (impl_->autoHdr.held()) { impl_->presentation.fullscreen = false; syncAutoWindowsHdr(true); }
    impl_->microphoneCheckHolders = 0;
    syncMicrophoneCheck();
    impl_->captureClipPreviewPool.clear();
    impl_->captureClipPreviewPool.waitForDone();
    saveExportQueue();
    // Before anything is torn down: this reads the playback position.
    // The overlay is a child window: it has to go before the video window does.
    flushHdrMemory();
    if (qApp) qApp->removeEventFilter(this);
    if (qApp) qApp->removeNativeEventFilter(&impl_->displayEventFilter);
    // rememberPosition(true) writes every preference, a pending volume included.
    if (impl_->volumeSaveTimer) impl_->volumeSaveTimer->stop();
    if (!impl_->lastAppliedPresetName.empty()) {
        impl_->prefs["presetCompareMode"] = impl_->compareMode;
        impl_->prefs["presetCompareBase"] = impl_->compareBase;
        impl_->prefs["presetCompareSplit"] = impl_->compareSplit;
    }
    rememberPosition(true);
    if (impl_->sessionSaveTimer) impl_->sessionSaveTimer->stop();
    if (!impl_->persistSession())
        framedoubler::log::error("ui-session", utf8Of(impl_->facade.error()).toStdString());
}



} // namespace framedoubler::ui
