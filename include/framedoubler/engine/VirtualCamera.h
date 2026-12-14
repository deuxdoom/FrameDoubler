#pragma once
#include "framedoubler/engine/PresentCapture.h"
#include <filesystem>
#include <memory>
#include <string>

namespace framedoubler::engine {
struct VirtualCameraStatus {
    bool active=false, installed=false;
    uint32_t width=0, height=0, consumerFps=0;
    uint32_t processingWidth=0, processingHeight=0;
    uint64_t frames=0, dropped=0;
    std::wstring error;
};

class VirtualCamera final : public PresentCapture {
public:
    VirtualCamera();
    ~VirtualCamera() override;
    bool start(uint32_t fps, std::wstring& error, const std::filesystem::path& dataDir);
    void stop();
    bool uninstall(std::wstring& error, const std::filesystem::path& dataDir);
    void sessionEnded();
    VirtualCameraStatus status() const;
    bool needsFrame() const override;
    bool receivesLiveFrames() const override;
    bool wantsSubtitleTexture() const override;
    bool record(ID3D12GraphicsCommandList*, const Frame&) override;
    void submitted(ID3D12Fence*, uint64_t) override;
    void discarded() override;
private:
    struct State;
    struct Worker;
    std::shared_ptr<State> state_;
    std::unique_ptr<Worker> worker_;
};
}
