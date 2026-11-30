// SPDX-License-Identifier: GPL-3.0-only
#include "framedoubler/engine/LiveScreenshot.h"
#include "framedoubler/Log.h"

#include <chrono>
#include <format>
#include <objbase.h>
#include <utility>

namespace framedoubler::engine {
namespace {
LiveScreenshot::Result writeScreenshot(std::wstring path, sink::ImageReadback readback) {
    const auto result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(result)) {
        log::warn("image-save", std::format("live screenshot COM initialization failed hr=0x{:08X}", unsigned(result)));
        return {std::move(path), false};
    }
    struct ComScope { ~ComScope() { CoUninitialize(); } } com;
    try {
        sink::RgbaImage raw;
        if (!sink::readImagePixels(readback, raw)) return {std::move(path), false};
        readback.buffer.Reset();
        const bool saved = sink::saveScreenshot(path, raw, readback.format);
        if (saved) log::info("image-save", std::format("live screenshot saved extent={}x{} toneMapped={}",
            raw.width, raw.height, readback.format != DXGI_FORMAT_R8G8B8A8_UNORM));
        return {std::move(path), saved};
    } catch (const std::exception& e) {
        log::warn("image-save", std::format("live screenshot write error: {}", e.what()));
        return {std::move(path), false};
    }
}
}

void LiveScreenshot::request(std::wstring path) {
    path_ = std::move(path);
}

bool LiveScreenshot::active() const {
    return !path_.empty() || writer_.valid() || failed_.has_value();
}

bool LiveScreenshot::needsFrame() const {
    return !path_.empty() && !readback_.buffer;
}

bool LiveScreenshot::record(ID3D12GraphicsCommandList* list, const Frame& frame) {
    if (!needsFrame() || frame.generated) return false;
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (!frame.texture || FAILED(frame.texture->GetDevice(IID_PPV_ARGS(&device))) ||
        !sink::prepareImageReadback(device.Get(), frame.texture, readback_)) {
        failed_ = Result{std::exchange(path_, {}), false};
        return false;
    }
    sink::recordImageReadback(list, frame.texture, readback_);
    return true;
}

void LiveScreenshot::submitted(ID3D12Fence* fence, uint64_t value) {
    if (readback_.buffer && !fence_) {
        fence_ = fence;
        fenceValue_ = value;
    }
}

void LiveScreenshot::discarded() {
    if (!fence_) readback_ = {};
}

std::optional<LiveScreenshot::Result> LiveScreenshot::poll() {
    if (failed_) return std::exchange(failed_, std::nullopt);
    if (fence_) {
        const auto completed = fence_->GetCompletedValue();
        if (completed == UINT64_MAX) {
            readback_ = {};
            fence_.Reset();
            return Result{std::exchange(path_, {}), false};
        }
        if (completed >= fenceValue_) {
            fence_.Reset();
            auto captured = std::exchange(readback_, {});
            auto path = std::exchange(path_, {});
            try {
                writer_ = std::async(std::launch::async, writeScreenshot, std::move(path), std::move(captured));
            } catch (const std::exception& e) {
                log::warn("image-save", std::format("live screenshot writer start failed: {}", e.what()));
                return Result{{}, false};
            }
        }
    }
    if (writer_.valid() && writer_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        return writer_.get();
    }
    return {};
}

std::optional<LiveScreenshot::Result> LiveScreenshot::finish() {
    if (auto result = poll()) return result;
    if (writer_.valid()) return writer_.get();
    return {};
}

} // namespace framedoubler::engine
