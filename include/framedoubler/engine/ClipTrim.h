// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <optional>
#include <string>

namespace framedoubler::engine {

// Cuts part of a recording without re-encoding (stream copy). The cut starts at the video keyframe at or
// before `start`, so `start` in the result is where it actually begins; it ends with the last packet up to `end`.
struct ClipTrimResult {
    bool ok = false;
    double start = 0, end = 0;   // seconds of the source the new file covers
    std::wstring error;
};

struct ClipTrimPreview {
    double start = 0;
    double end = 0;
    double lastVideo = 0;
};

double clipDuration(const std::wstring& path);   // seconds, 0 when unknown
std::optional<ClipTrimPreview> previewClipTrim(const std::wstring& path, double start, double end);
ClipTrimResult trimClip(const std::wstring& input, const std::wstring& output, double start, double end);

} // namespace framedoubler::engine
