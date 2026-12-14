#pragma once
#include "framedoubler/Brand.h"
#include <guiddef.h>

// Stable across portable copies and updates.
inline constexpr GUID CLSID_FrameDoubler_VirtualVideo = {
    0x7a372a78,0x2476,0x413f,{0xbe,0x72,0x17,0x82,0xc8,0x67,0xca,0xeb}};
inline constexpr wchar_t FrameDoublerCameraClsid[] = L"{7A372A78-2476-413F-BE72-1782C867CAEB}";
