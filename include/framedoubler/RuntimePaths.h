#pragma once

#include <filesystem>
#include <string>

namespace framedoubler::runtime {

// UTF-8 text for logs; path::string() throws outside the ANSI code page.
inline std::string pathText(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

std::filesystem::path applicationRoot();
std::filesystem::path shaderDirectory();
std::filesystem::path localRuntimeDirectory();
std::filesystem::path librariesDirectory();
std::filesystem::path downloadDirectory();
std::filesystem::path userDataDirectory();
std::filesystem::path logsDirectory();
bool stagePortableMigration(const std::filesystem::path& source, const std::filesystem::path& target,
                            std::error_code& error);
void finishPortableMigration();

} // namespace framedoubler::runtime
