#include "framedoubler/ui/QmlDiskCache.h"

#include <QDir>

namespace framedoubler::ui {

void configureQmlDiskCache(const QString& cacheRoot) {
    if (!qEnvironmentVariableIsEmpty("QML_DISK_CACHE_PATH") || cacheRoot.isEmpty()) return;
    const auto path = QDir::toNativeSeparators(QDir(cacheRoot).filePath(QStringLiteral("qt-qml")));
    const auto local = path.toLocal8Bit();
    if (QString::fromLocal8Bit(local) == path) qputenv("QML_DISK_CACHE_PATH", local);
}

}
