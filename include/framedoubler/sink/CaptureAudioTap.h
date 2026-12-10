// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <objbase.h>
#include "framedoubler/sink/AudioFormat.h"
#include <memory>
#include <vector>

namespace framedoubler::sink {

class CaptureAudioTap final {
public:
    struct Block {
        std::vector<float> samples;
        AudioFormat format;
        int64_t firstSampleUs = 0;
        bool discontinuity = false;
    };

    CaptureAudioTap();
    ~CaptureAudioTap();
    CaptureAudioTap(const CaptureAudioTap&) = delete;
    CaptureAudioTap& operator=(const CaptureAudioTap&) = delete;

    bool next(Block& block);
    void clear();

    static bool active();
    static void publish(const void* pcm, size_t bytes, const WavePcmFormat& format,
                        uint64_t session, double ptsMs, int64_t arrivalUs, bool discontinuity);

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace framedoubler::sink
