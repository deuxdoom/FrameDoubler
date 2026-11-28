// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DosukaSOL and the PushFPS contributors. Part of PushFPS, a modified version of Veyra.
// Ported from PushFPS 4.5.5 (src/ui/bridge/PushFps.cpp) on 2026-11-27.
// Only what the ported dialogs use is here; files are named for FrameDoubler (*.fdpreset, also reading *.pushfps).
#include "../QmlPlayerBridge_p.h"
#include "framedoubler/Brand.h"
#include "framedoubler/Log.h"
#include "framedoubler/engine/FdHud.h"
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QImage>
#include <QStandardPaths>
#include <QUrl>
#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace framedoubler::ui {

// --- "Exclude all effects" regions (game presets, HUD dialog) --------------------
bool QmlPlayerBridge::fdSetExclusionRegions(const QVariantList& regions, double feather) {
    std::array<engine::ProtectionRect, 4> rects{};
    size_t count = 0;
    for (const auto& item : regions) {
        if (count >= rects.size()) break;
        const auto r = item.toMap();
        const auto num = [&](const char* key) {
            const double v = r.value(key).toDouble();
            return float(std::isfinite(v) ? std::clamp(v, 0.0, 1.0) : 0.0);
        };
        engine::ProtectionRect q{std::min(num("left"), num("right")), std::min(num("top"), num("bottom")),
                                 std::max(num("left"), num("right")), std::max(num("top"), num("bottom")), r.value("ellipse").toBool()};
        if (q.right - q.left < 0.005f || q.bottom - q.top < 0.005f) continue;
        rects[count++] = q;
    }
    const float px = float(std::isfinite(feather) ? std::clamp(feather, 0.0, 64.0) : 8.0);
    if (count == 0 && !impl_->chain.firstOf(engine::EffectType::Exclusion)) return true;  // nothing to turn off
    const bool ok = editProtection([&](engine::ChainNode& node) {
        node.protection.regions = rects;
        node.protection.featherPixels = px;
        node.protection.enabled = count > 0;
        node.enabled = count > 0;
        return true;
    }, true);
    framedoubler::log::info("push-presets", std::format("exclusion regions={} feather={:.1f} accepted={}", count, px, ok));
    return ok;
}

// --- sharing a game preset as text ----------------------------------------------
bool QmlPlayerBridge::fdCopyText(const QString& text) {
    auto* clipboard = QGuiApplication::clipboard();
    if (!clipboard || text.size() > 1 << 20) return false;
    clipboard->setText(text);
    return true;
}

QString QmlPlayerBridge::fdImportTextFile(const QString& title) {
    const QString path = QFileDialog::getOpenFileName(nullptr, title, QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
                                                      tr("FrameDoubler 게임 프리셋 (*.fdpreset *.pushfps);;모든 파일 (*)"));
    if (path.isEmpty()) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024) { emit notice(tr("无法读取文件：%1").arg(path), true); return {}; }
    return QString::fromUtf8(file.readAll());
}

bool QmlPlayerBridge::fdExportTextFile(const QString& title, const QString& suggestedName, const QString& text) {
    QString base = suggestedName;
    for (const QChar c : QStringLiteral("\\/:*?\"<>|")) base.replace(c, QLatin1Char('_'));
    const QString path = QFileDialog::getSaveFileName(nullptr, title,
        QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath(base + QStringLiteral(".fdpreset")),
        tr("FrameDoubler 게임 프리셋 (*.fdpreset)"));
    if (path.isEmpty()) return false;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(text.toUtf8()) < 0) {
        emit notice(tr("无法保存文件：%1").arg(path), true);
        return false;
    }
    emit notice(tr("已保存：%1").arg(QDir::toNativeSeparators(path)), false);
    return true;
}

// --- automatic HUD detection ------------------------------------------------------
bool QmlPlayerBridge::fdStartHudDetection(int samples) {
    if (!hasSource()) { emit notice(tr("没有正在播放的画面，无法识别 HUD"), true); return false; }
    impl_->engine.startHudDetection(uint32_t(std::clamp(samples, 1, 32)), 350);
    return true;
}

void QmlPlayerBridge::fdCancelHudDetection() { impl_->engine.cancelHudDetection(); }

QVariantMap QmlPlayerBridge::fdHudDetection() {
    const auto st = impl_->engine.hudDetection();
    QVariantMap m;
    m["running"] = st.running;
    m["done"] = st.done;
    m["failed"] = st.failed;
    m["taken"] = int(st.taken);
    m["target"] = int(st.target);
    m["error"] = st.error.empty() ? QString() : uiText(st.error);
    m["tooStill"] = st.detection.tooStill;
    m["motion"] = st.detection.motion;
    m["revision"] = QVariant::fromValue(qulonglong(st.revision));
    QVariantList regions;
    for (const auto& r : st.detection.regions)
        regions << QVariantMap{{"left", r.left}, {"top", r.top}, {"right", r.right}, {"bottom", r.bottom}, {"ellipse", false}};
    m["regions"] = regions;
    // The last frame taken, for the box editor: written once per run.
    if (st.done && st.preview.size() == size_t(engine::hud::kPreviewWidth) * engine::hud::kPreviewHeight * 3 &&
        st.revision != impl_->hudPreviewRevision) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        const QString path = QDir(dir).filePath(QStringLiteral("framedoubler-hud-%1.png").arg(qulonglong(st.revision)));
        const QImage image(st.preview.data(), int(engine::hud::kPreviewWidth), int(engine::hud::kPreviewHeight),
                           int(engine::hud::kPreviewWidth * 3), QImage::Format_RGB888);
        if (image.save(path)) {
            if (!impl_->hudPreviewPath.isEmpty() && impl_->hudPreviewPath != path) QFile::remove(impl_->hudPreviewPath);
            impl_->hudPreviewPath = path;
        }
        impl_->hudPreviewRevision = st.revision;
    }
    m["preview"] = st.done && !impl_->hudPreviewPath.isEmpty() && st.revision == impl_->hudPreviewRevision
        ? QUrl::fromLocalFile(impl_->hudPreviewPath).toString() : QString();
    return m;
}

} // namespace framedoubler::ui
