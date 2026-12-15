// SPDX-License-Identifier: GPL-3.0-only
#include "framedoubler/sink/CaptureAudioTap.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <mutex>

extern "C" {
#include <libswresample/swresample.h>
}

namespace framedoubler::sink {
namespace {
constexpr int outputRate = 48000;
constexpr int64_t maxBufferUs = 500000;
constexpr size_t maxPackets = 128;
constexpr int64_t maxPacketAgeUs = 350000;
constexpr int64_t clockToleranceUs = 40000;
constexpr int64_t repeatWindowUs = 2000000;

struct Packet {
    std::vector<uint8_t> bytes;
    WavePcmFormat format;
    uint64_t session = 0;
    double ptsMs = 0;
    int64_t firstSampleUs = 0;
    int64_t durationUs = 0;
    bool discontinuity = false;
};

// Leave time for delivery even when the driver batches half a second of PCM.
int64_t captureStartUs(const Packet& packet) {
    return packet.firstSampleUs + std::max<int64_t>(0, packet.durationUs - maxPacketAgeUs);
}

std::mutex tapMutex;
std::vector<CaptureAudioTap*> taps;
std::atomic<bool> tapActive{false};

bool sameFormat(const WavePcmFormat& lhs, const WavePcmFormat& rhs) {
    return lhs.layout == rhs.layout && lhs.wave.nSamplesPerSec == rhs.wave.nSamplesPerSec &&
        lhs.wave.wBitsPerSample == rhs.wave.wBitsPerSample && lhs.validBits == rhs.validBits &&
        lhs.floating == rhs.floating;
}

bool needsUnpacking(const WavePcmFormat& format) {
    return !format.floating && (format.wave.wBitsPerSample == 24 || format.validBits < format.wave.wBitsPerSample);
}
}

struct CaptureAudioTap::State {
    std::deque<std::shared_ptr<Packet>> queued;
    int64_t queuedUs = 0;
    bool lost = false;

    SwrContext* resampler = nullptr;
    WavePcmFormat format;
    uint64_t session = 0;
    double expectedPtsMs = 0;
    int64_t firstSampleUs = 0, outputFrames = 0, lastEndUs = 0;
    int64_t lastBreakHintUs = 0;
    bool resetPending = true;
    std::vector<int32_t> unpacked;

    ~State() { swr_free(&resampler); }

    bool reset(const Packet& packet) {
        swr_free(&resampler);
        AVChannelLayout layout{};
        if (av_channel_layout_from_mask(&layout, packet.format.layout.mask) < 0) return false;
        const auto& wave = packet.format.wave;
        const auto sample = packet.format.floating ? AV_SAMPLE_FMT_FLT :
            wave.wBitsPerSample == 16 && !needsUnpacking(packet.format) ? AV_SAMPLE_FMT_S16 : AV_SAMPLE_FMT_S32;
        const int configured = swr_alloc_set_opts2(&resampler, &layout, AV_SAMPLE_FMT_FLT, outputRate,
                                                   &layout, sample, wave.nSamplesPerSec, 0, nullptr);
        av_channel_layout_uninit(&layout);
        if (configured < 0 || !resampler || swr_init(resampler) < 0) {
            swr_free(&resampler);
            return false;
        }
        format = packet.format;
        session = packet.session;
        firstSampleUs = captureStartUs(packet);
        outputFrames = 0;
        return true;
    }
};

CaptureAudioTap::CaptureAudioTap() : state_(std::make_unique<State>()) {
    std::lock_guard lock(tapMutex);
    taps.push_back(this);
    tapActive.store(true, std::memory_order_release);
}

CaptureAudioTap::~CaptureAudioTap() {
    std::lock_guard lock(tapMutex);
    std::erase(taps, this);
    tapActive.store(!taps.empty(), std::memory_order_release);
}

bool CaptureAudioTap::active() { return tapActive.load(std::memory_order_acquire); }

void CaptureAudioTap::publish(const void* pcm, size_t bytes, const WavePcmFormat& format,
                              uint64_t session, double ptsMs, int64_t arrivalUs, bool discontinuity) {
    if (!pcm || !format.layout.valid() || !format.validBits || format.validBits > format.wave.wBitsPerSample ||
        !format.wave.nSamplesPerSec || !format.wave.nBlockAlign ||
        !bytes || bytes % format.wave.nBlockAlign) return;
    const auto duration = int64_t(bytes / format.wave.nBlockAlign) * 1000000 / format.wave.nSamplesPerSec;
    if (duration > maxBufferUs) return;
    std::lock_guard lock(tapMutex);
    if (taps.empty()) return;
    auto packet = std::make_shared<Packet>();
    const auto* data = static_cast<const uint8_t*>(pcm);
    packet->bytes.assign(data, data + bytes);
    packet->format = format;
    packet->session = session;
    packet->ptsMs = ptsMs;
    packet->firstSampleUs = arrivalUs - duration;
    packet->durationUs = duration;
    packet->discontinuity = discontinuity;
    for (const auto tap : taps) {
        auto& s = *tap->state_;
        while (!s.queued.empty() && (s.queuedUs + duration > maxBufferUs || s.queued.size() == maxPackets)) {
            s.queuedUs -= s.queued.front()->durationUs;
            s.queued.pop_front();
            s.lost = true;
        }
        s.queued.push_back(packet);
        s.queuedUs += duration;
    }
}

void CaptureAudioTap::clear() {
    std::lock_guard lock(tapMutex);
    state_->queued.clear();
    state_->queuedUs = 0;
    state_->lost = true;
}

bool CaptureAudioTap::next(Block& block) {
    auto& s = *state_;
    for (;;) {
        std::shared_ptr<Packet> packet;
        bool lost = false;
        {
            std::lock_guard lock(tapMutex);
            if (s.queued.empty()) return false;
            lost = s.lost;
            s.lost = false;
            packet = std::move(s.queued.front());
            s.queued.pop_front();
            s.queuedUs -= packet->durationUs;
        }

        const bool newStream = !s.resampler || lost || packet->session != s.session ||
            !sameFormat(packet->format, s.format);
        const auto arrivalGap = std::abs(packet->firstSampleUs - s.lastEndUs);
        const auto arrival = packet->firstSampleUs + packet->durationUs;
        const bool hint = packet->discontinuity || (!newStream && std::abs(packet->ptsMs - s.expectedPtsMs) > 45);
        // Some drivers flag every packet despite uninterrupted delivery.
        const bool repeated = s.lastBreakHintUs && arrival - s.lastBreakHintUs < repeatWindowUs;
        if (newStream || arrivalGap > 140000 || (hint && (!repeated || arrivalGap > 45000))) {
            s.resetPending = true;
            if (!s.reset(*packet)) continue;
            s.lastBreakHintUs = 0;
        } else {
            // Correct accumulated device drift without restarting the recognition window.
            const auto expected = s.firstSampleUs + s.outputFrames * 1000000 / outputRate;
            const auto skew = captureStartUs(*packet) - expected;
            const auto excess = skew - std::clamp(skew, -clockToleranceUs, clockToleranceUs);
            const auto step = std::min<int64_t>(10000, packet->durationUs / 2);
            s.firstSampleUs += std::clamp(excess, -step, step);
        }
        if (hint) s.lastBreakHintUs = arrival;
        s.lastEndUs = arrival;
        s.expectedPtsMs = packet->ptsMs + packet->durationUs / 1000.0;

        const auto& wave = packet->format.wave;
        const int frames = int(packet->bytes.size() / wave.nBlockAlign);
        const auto channels = packet->format.layout.channels;
        const auto* pcm = packet->bytes.data();
        if (needsUnpacking(packet->format)) {
            s.unpacked.resize(size_t(frames) * channels);
            const unsigned width = wave.wBitsPerSample / 8;
            const uint32_t mask = ~uint32_t(0) << (32 - packet->format.validBits);
            for (size_t i = 0; i < s.unpacked.size(); ++i, pcm += width) {
                uint32_t packed = 0;
                for (unsigned byte = 0; byte < width; ++byte)
                    packed |= uint32_t(pcm[byte]) << (32 - wave.wBitsPerSample + 8 * byte);
                s.unpacked[i] = std::bit_cast<int32_t>(packed & mask);
            }
            pcm = reinterpret_cast<const uint8_t*>(s.unpacked.data());
        }
        const int capacity = swr_get_out_samples(s.resampler, frames);
        if (capacity <= 0) continue;
        block.samples.resize(size_t(capacity) * channels);
        uint8_t* dest[] = {reinterpret_cast<uint8_t*>(block.samples.data())};
        const int converted = swr_convert(s.resampler, dest, capacity, &pcm, frames);
        if (converted < 0) swr_free(&s.resampler);
        if (converted <= 0) continue;
        block.samples.resize(size_t(converted) * channels);
        for (auto& sample : block.samples)
            if (!std::isfinite(sample)) sample = 0;
        block.format = packet->format.layout;
        block.firstSampleUs = s.firstSampleUs + s.outputFrames * 1000000 / outputRate;
        block.discontinuity = s.resetPending;
        s.resetPending = false;
        s.outputFrames += converted;
        return true;
    }
}

} // namespace framedoubler::sink
