#pragma once

#include <QString>

namespace framedoubler::ui {
bool configureQmlDiskCache(const QString& cacheRoot);
void cleanLegacyQmlCache(const QString& cacheRoot);
}
