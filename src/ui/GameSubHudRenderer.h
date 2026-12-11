// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QObject>
#include <QSize>
#include <QUrl>
#include <QVariantMap>
#include <memory>

namespace framedoubler::engine { class GpuOverlayMailbox; }

namespace framedoubler::ui {

class GameSubHudRenderer final : public QObject {
public:
    GameSubHudRenderer(engine::GpuOverlayMailbox& output, QObject* parent);
    ~GameSubHudRenderer() override;
    bool update(const QUrl& source, QSize canvas, const QVariantMap& state);
    void stop();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace framedoubler::ui
