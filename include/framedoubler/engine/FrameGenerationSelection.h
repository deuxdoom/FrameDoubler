// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "framedoubler/engine/EnhancementSettings.h"

namespace framedoubler::engine {
struct FrameGenerationAvailability {
    bool dlss = false, vfg = false, anr = false;
    constexpr bool supports(FrameGenerationBackend backend) const {
        switch (backend) {
        case FrameGenerationBackend::Dlss: return dlss;
        case FrameGenerationBackend::Vfg: return vfg;
        case FrameGenerationBackend::Anr: return anr;
        }
        return false;
    }
};
// Keep usable manual choices. An unavailable saved choice moves to DLSS FG, then
// to NVIDIA VFG (e.g. RTX 30, which runs VFG through its experimental path).
constexpr FrameGenerationBackend restoredFrameGenerationBackend(
    FrameGenerationBackend saved, FrameGenerationAvailability available) {
    if (available.supports(saved)) return saved;
    if (available.dlss) return FrameGenerationBackend::Dlss;
    if (available.vfg) return FrameGenerationBackend::Vfg;
    return saved; // No provider: the caller disables the effect with its reason.
}
}
