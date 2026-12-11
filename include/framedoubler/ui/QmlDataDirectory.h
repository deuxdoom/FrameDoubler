#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace framedoubler::ui {

struct QmlDataMigrationResult {
    bool ok = false;
    std::size_t copied = 0;
    std::string error;
};

// Copies known user settings once. The legacy directory is always read-only.
QmlDataMigrationResult prepareQmlDataDirectory(const std::filesystem::path& legacy,
                                               const std::filesystem::path& current);
QmlDataMigrationResult migratePortableData(const std::filesystem::path& downloads,
                                          const std::filesystem::path& userData,
                                          const std::filesystem::path& libraries);

} // namespace framedoubler::ui
