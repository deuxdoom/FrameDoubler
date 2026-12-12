#pragma once
#include <dxgi.h>
#include <algorithm>
#include <cstdint>

namespace framedoubler::gfx {

inline bool usableDisplayObservation(const DXGI_FRAME_STATISTICS& stats, bool variableRefresh) {
    return stats.PresentCount && (variableRefresh ||
        (stats.PresentRefreshCount && stats.SyncRefreshCount && stats.SyncQPCTime.QuadPart > 0));
}

inline int64_t namedDisplayQpc(const DXGI_FRAME_STATISTICS& stats, int64_t submitted, bool tearingAllowed) {
    if (tearingAllowed || !stats.PresentRefreshCount || stats.PresentRefreshCount != stats.SyncRefreshCount ||
        submitted <= 0 || stats.SyncQPCTime.QuadPart < submitted) return 0;
    return stats.SyncQPCTime.QuadPart;
}

inline unsigned minimumReplacedPresents(unsigned presents, unsigned refreshes, unsigned confirmedRepeats) {
    // The newest ID was observed even when the driver reports no free refresh slot.
    const unsigned available = std::max(1u, refreshes - std::min(refreshes, confirmedRepeats));
    return presents > available ? presents - available : 0;
}
}
