#pragma once

#include <cstdint>

namespace framedoubler::ui {

struct CaptureUiRefresh {
    struct Interval {
        const uint64_t period;
        uint64_t next = 0;
        bool pending = false;

        bool take(uint64_t now) {
            if (!pending || now < next) return false;
            pending = false;
            next = now + period;
            return true;
        }
    };

    Interval stats{100}, meters{40};
    void markPending(bool pending) { stats.pending = meters.pending = pending; }
};

} // namespace framedoubler::ui
