#pragma once
#include "framedoubler/RuntimePaths.h"
#include <filesystem>
#include <format>

namespace framedoubler::engine {
inline std::filesystem::path vfgFaultRecord(unsigned deviceId,const std::wstring& driver) {
    if(driver.empty()||driver.size()>64||driver.find_first_not_of(L"0123456789.")!=std::wstring::npos)return {};
    const auto dir=runtime::userDataDirectory();
    if(dir.empty())return {};
    return dir/std::format(L"vfg-ada-{:04x}-{}.low",deviceId,driver);
}
inline bool vfgFaultRecorded(const std::filesystem::path& path) {
    std::error_code ec;
    return !path.empty()&&std::filesystem::is_regular_file(std::filesystem::symlink_status(path,ec));
}
}
