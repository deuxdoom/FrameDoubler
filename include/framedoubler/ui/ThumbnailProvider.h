#pragma once

#include <QQuickImageProvider>
#include <QString>

#include <cstdint>

namespace framedoubler::ui {

// Image.asynchronous keeps demux and software decode off the QML render thread.
// This decoder owns its own FFmpeg context and never reads the playback swapchain.
class ThumbnailProvider final : public QQuickImageProvider {
public:
    ThumbnailProvider();
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

private:
    static QImage frameAt(const QString& path, int64_t milliseconds);
};

} // namespace framedoubler::ui
