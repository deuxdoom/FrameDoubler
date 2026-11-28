#pragma once
#include <cstddef>
#include <optional>
#include "framedoubler/sink/AudioFormat.h"
namespace framedoubler::sink {
class AudioPcmSource {
public:
    virtual ~AudioPcmSource() = default;
    virtual AudioFormat pcmFormat()const{return {};}
    virtual size_t pull(float* interleaved, size_t frames, double* firstPtsMs) = 0;
    virtual std::optional<double> lastPullEndPtsMs()const{return {};}
    virtual bool padUnderruns()const{return true;}
    // Optional diagnostic observer, invoked on the audio owner after a successful
    // endpoint write. Never enabled by ordinary playback sources.
    virtual void observeRenderedPcm(const float*,size_t,unsigned,unsigned){}
};
}
