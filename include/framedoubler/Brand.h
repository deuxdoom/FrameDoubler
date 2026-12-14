#pragma once
// FrameDoubler product identity: the one place that names the product and its GitHub home.
//
// FrameDoubler is based on Veyra (https://github.com/Likely7/Veyra-NRVideo), GPL-3.0; the credit below stays.
namespace framedoubler::brand {
inline constexpr const char* kProductName = "FrameDoubler";
inline constexpr const wchar_t* kProductNameW = L"FrameDoubler";
inline constexpr wchar_t kVirtualCameraName[] = L"FrameDoubler Virtual Camera";
// File and folder names the user sees (recordings, replays, screenshots).
inline constexpr const wchar_t* kFilePrefixW = L"FrameDoubler";

// GitHub repository that publishes FrameDoubler releases. The update checker only accepts a
// release page under kReleaseTagPathPrefix, so these must match the repository's exact case.
inline constexpr const char* kRepositoryUrl = "https://github.com/deuxdoom/FrameDoubler";
inline constexpr const char* kHomepageUrl = "https://deuxdoom.github.io/FrameDoubler/";
inline constexpr const char* kReadmeUrl = "https://github.com/deuxdoom/FrameDoubler#readme";
inline constexpr const char* kIssuesUrl = "https://github.com/deuxdoom/FrameDoubler/issues";
inline constexpr const char* kDiscordInviteUrl = "https://discord.gg/G6PteTNTqg";
inline constexpr const char* kReleasesUrl = "https://github.com/deuxdoom/FrameDoubler/releases";
inline constexpr const char* kLatestReleaseApi = "https://api.github.com/repos/deuxdoom/FrameDoubler/releases/latest";
inline constexpr const char* kLatestReleaseApiPath = "/repos/deuxdoom/FrameDoubler/releases/latest";
inline constexpr const char* kReleaseTagPathPrefix = "/deuxdoom/FrameDoubler/releases/tag/";
inline constexpr const char* kReleaseDownloadPathPrefix = "/deuxdoom/FrameDoubler/releases/download/v";
inline constexpr const char* kGameSubCatalogUrl = "https://github.com/deuxdoom/FrameDoubler/releases/download/GameSub/gamesub-manifest.json";
inline constexpr const char* kGameSubDriveFolderUrl = "https://drive.google.com/drive/folders/1dT5dEUzTvVFv3NLEn2Y6_MEXYu5erpCW";

inline constexpr const char* kSongGryllsRepositoryUrl = "https://github.com/sogngrylls/GTA6-Veyra-Korean-Patch";
inline constexpr const char* kSongGryllsReleasesUrl = "https://github.com/sogngrylls/GTA6-Veyra-Korean-Patch/releases/";
inline constexpr const char* kSongGryllsLatestApi = "https://api.github.com/repos/sogngrylls/GTA6-Veyra-Korean-Patch/releases/latest";
inline constexpr const char* kSongGryllsAuthorUrl = "https://www.youtube.com/@SongGrylls";

// NVIDIA runtime: Veyra's portable release by default, FrameDoubler's own release as the backup.
inline constexpr const char* kVeyraRuntimeReleaseUrl = "https://github.com/Likely7/Veyra-NRVideo/releases/tag/v2.2.5";
inline constexpr const char* kVeyraRuntimeDownloadUrl = "https://github.com/Likely7/Veyra-NRVideo/releases/download/v2.2.5/Veyra-2.2.5-NVIDIA-win64-portable.zip";
inline constexpr const char* kRuntimeReleaseUrl = "https://github.com/deuxdoom/FrameDoubler/releases/tag/nvidia-runtime";
inline constexpr const char* kRuntimeDownloadUrl = "https://github.com/deuxdoom/FrameDoubler/releases/download/nvidia-runtime/NVIDIA-runtime-310.9.16.zip";

// The project FrameDoubler is built on; credited in About and the README.
inline constexpr const char* kUpstreamName = "Veyra";
inline constexpr const char* kUpstreamUrl = "https://github.com/Likely7/Veyra-NRVideo";
// Features ported from PushFPS (DosukaSOL); credited in About.
inline constexpr const char* kPushFpsUrl = "https://github.com/DosukaSOL/PushFPS";
inline constexpr const char* kLicenseUrl = "https://github.com/deuxdoom/FrameDoubler/blob/main/LICENSE";
}
