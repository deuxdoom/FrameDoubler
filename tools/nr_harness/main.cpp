// framedoubler_nr_harness - Phase 1 Feature 18 native harness.
// Modes (added task by task per the backlog):
//   --load-only --runtime-dir <abs>   core init + snippet load + exports + teardown
// Full frame-loop mode (Proxy -> Feature 18 -> Raw, 300 evaluates, captures,
// JSON summary) arrives with P1.4-P1.6.
#include <windows.h>
#include <d3d12.h>

#include <cstdint>
#include <format>
#include <fstream>
#include <string>

#include "framedoubler/FileIdentity.h"
#include "framedoubler/Log.h"
#include "framedoubler/NgxResult.h"
#include "framedoubler/Result.h"
#include "framedoubler/gfx/CommandSlotRing.h"
#include "framedoubler/gfx/D3D12DeviceContext.h"
#include "framedoubler/ngx/DlssNrParameters.h"
#include "framedoubler/ngx/DlssNrRuntimeAdapter.h"
#include "framedoubler/ngx/NgxCoreHost.h"
#include "framedoubler/ngx/NgxParameters.h"

#include "frame_loop.h"
#include "parity_compare.h"
#include "sr_test.h"

namespace {

constexpr uint64_t kExpectedDllSize = 165840496ull;
const char* kExpectedDllSha256 = "E16BCF15E16E13F527491CDF7845B2FE6521A738D8F7C9C721866A8496E1FC8E";
const wchar_t* kExpectedDllFileVersion = L"310.8.0.0";

std::string narrow(const std::wstring& text)
{
    if (text.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string converted(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), converted.data(), length, nullptr, nullptr);
    return converted;
}

// Minimal string scan for the tiny identity file written once by
// stage-runtime.ps1 ({"...": "value"} triplets only); not a general parser.
std::string scanJsonStringField(const std::string& text, const char* key)
{
    const std::string needle = std::string("\"") + key + "\"";
    size_t position = text.find(needle);
    if (position == std::string::npos) {
        return {};
    }
    position = text.find(':', position + needle.size());
    if (position == std::string::npos) {
        return {};
    }
    position = text.find('"', position);
    if (position == std::string::npos) {
        return {};
    }
    const size_t start = position + 1;
    const size_t end = text.find('"', start);
    if (end == std::string::npos) {
        return {};
    }
    return text.substr(start, end - start);
}

struct LocalIdentity {
    std::string projectId;
    std::string engineVersion;
};

bool loadLocalIdentity(const std::wstring& runtimeDir, LocalIdentity& identity)
{
    const std::wstring configPath = runtimeDir + L"\\..\\config\\ngx-local.json";
    std::ifstream stream(configPath, std::ios::binary);
    if (!stream.is_open()) {
        framedoubler::log::error("harness", std::format("load-only: identity file missing path={}", narrow(configPath)));
        return false;
    }
    std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    identity.projectId = scanJsonStringField(text, "ngxProjectId");
    identity.engineVersion = scanJsonStringField(text, "engineVersion");
    if (identity.projectId.empty() || identity.engineVersion.empty()) {
        framedoubler::log::error("harness", "load-only: identity file missing ngxProjectId/engineVersion");
        return false;
    }
    framedoubler::log::info("harness", std::format("load-only: local identity projectId={} engineVersion={}",
        identity.projectId, identity.engineVersion));
    return true;
}

// P1.3 caller-compatibility boundary battery (Playbook 8.3). Runs against the
// installed shim without needing a D3D12 device or NGX core session.
int runShimTest(const std::wstring& runtimeDir)
{
    const std::wstring dllPath = runtimeDir + L"\\nvngx_dlssnr.dll";
    framedoubler::FileIdentity dllIdentity{};
    framedoubler::IdentityError dllError = framedoubler::IdentityError::None;
    if (!framedoubler::computeFileIdentity(dllPath, dllIdentity, dllError) ||
        dllIdentity.sizeBytes != kExpectedDllSize ||
        dllIdentity.sha256Upper != kExpectedDllSha256) {
        framedoubler::log::error("harness", "shim-test: staged runtime identity mismatch");
        return 3;
    }

    framedoubler::ngx::DlssNrRuntimeAdapter adapter;
    framedoubler::Status status = framedoubler::Status::Ok;
    if (!adapter.load(runtimeDir, status)) {
        framedoubler::log::error("harness", std::format("shim-test: adapter load failed status={}", framedoubler::statusString(status)));
        return 9;
    }
    if (!adapter.installCallerCompatibility(status)) {
        framedoubler::log::error("harness", std::format("shim-test: shim install failed status={}", framedoubler::statusString(status)));
        adapter.unload();
        return 10;
    }

    constexpr DWORD kSentinelError = 0x1234;
    int failures = 0;
    const auto check = [&failures](const char* name, bool ok, const std::string& detail) {
        framedoubler::log::info("harness", std::format("shim-test[{}] {} {}", ok ? "PASS" : "FAIL", name, detail));
        if (!ok) {
            ++failures;
        }
    };

    HMODULE caller = framedoubler::ngx::DlssNrRuntimeAdapter::testCallerModule();
    check("caller-module-resolved", caller != nullptr, std::format("module=0x{:016X}", reinterpret_cast<uintptr_t>(caller)));

    // 1. size == 0: return 0, buffer untouched, last-error unchanged.
    {
        wchar_t buffer[16]{};
        wmemset(buffer, 0xABCD, 16);
        SetLastError(kSentinelError);
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(caller, buffer, 0);
        check("zero-size", ret == 0 && buffer[0] == static_cast<wchar_t>(0xABCD) && GetLastError() == kSentinelError,
            std::format("ret={} buffer0=0x{:04X} lastError=0x{:X}", ret, static_cast<unsigned>(buffer[0]), GetLastError()));
    }

    // 2. too-small buffer (size 5): truncate, NUL at [size-1], return size,
    //    last-error ERROR_INSUFFICIENT_BUFFER.
    {
        wchar_t buffer[8]{};
        SetLastError(kSentinelError);
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(caller, buffer, 5);
        const bool ok = ret == 5 && wcsncmp(buffer, L"nvng", 4) == 0 && buffer[4] == L'\0' &&
            GetLastError() == ERROR_INSUFFICIENT_BUFFER;
        check("too-small-truncates", ok,
            std::format("ret={} buffer={} lastError=0x{:X} expectedError=0x{:X}", ret, narrow(buffer), GetLastError(), ERROR_INSUFFICIENT_BUFFER));
    }

    // 3. exact fit (10 wchar = 9 chars + NUL): return 9, full name, no error change.
    {
        wchar_t buffer[16]{};
        SetLastError(kSentinelError);
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(caller, buffer, 10);
        check("exact-10-wchars", ret == 9 && wcscmp(buffer, L"nvngx.dll") == 0 && GetLastError() == kSentinelError,
            std::format("ret={} buffer={} lastError=0x{:X}", ret, narrow(buffer), GetLastError()));
    }

    // 4. roomy buffer (64): same as exact fit.
    {
        wchar_t buffer[64]{};
        SetLastError(kSentinelError);
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(caller, buffer, 64);
        check("roomy-64", ret == 9 && wcscmp(buffer, L"nvngx.dll") == 0,
            std::format("ret={} buffer={}", ret, narrow(buffer)));
    }

    // 5. nullptr module forwards to the real API (current executable path).
    {
        wchar_t buffer[MAX_PATH]{};
        SetLastError(kSentinelError);
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(nullptr, buffer, MAX_PATH);
        check("null-module-forwards", ret > 0 && ret < MAX_PATH && wcscmp(buffer, L"nvngx.dll") != 0,
            std::format("ret={} path={}", ret, narrow(buffer)));
    }

    // 6. non-caller module (kernel32) forwards to the real API.
    {
        wchar_t buffer[MAX_PATH]{};
        const HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
        const DWORD ret = framedoubler::ngx::DlssNrRuntimeAdapter::testShimGetModuleFileNameW(kernel32, buffer, MAX_PATH);
        check("other-module-forwards", kernel32 != nullptr && ret > 0 && wcsstr(buffer, L"KERNEL32") != nullptr,
            std::format("ret={} path={}", ret, narrow(buffer)));
    }

    // 7. restore must clear the installed flag (unload verifies the slot again).
    adapter.restoreCallerCompatibility();
    check("restore-reported-clean", !adapter.callerCompatibilityInstalled(), "flag cleared");

    // Reverse teardown (unload restores the IAT again as defense in depth).
    adapter.unload();

    if (failures != 0) {
        framedoubler::log::error("harness", std::format("shim-test: FAIL ({} failing checks)", failures));
        return 11;
    }
    framedoubler::log::info("harness", "shim-test: PASS (all boundary checks)");
    return 0;
}

// P1.4: Feature 18 Create through the signed snippet, Playbook 8.4 order.
int runCreateTest(const std::wstring& runtimeDir, uint32_t width, uint32_t height)
{
    const std::wstring dllPath = runtimeDir + L"\\nvngx_dlssnr.dll";
    framedoubler::FileIdentity dllIdentity{};
    framedoubler::IdentityError dllError = framedoubler::IdentityError::None;
    if (!framedoubler::computeFileIdentity(dllPath, dllIdentity, dllError) ||
        dllIdentity.sizeBytes != kExpectedDllSize ||
        dllIdentity.sha256Upper != kExpectedDllSha256 ||
        !dllIdentity.signatureValid ||
        !dllIdentity.signerIsNvidia) {
        framedoubler::log::error("harness", "create-test: staged runtime identity mismatch");
        return 3;
    }

    // 1. Device context + slot ring (Create needs a real command list).
#if defined(FRAMEDOUBLER_D3D12_DEBUG)
    constexpr bool kDebugLayerByBuild = true;
#else
    constexpr bool kDebugLayerByBuild = false;
#endif
    framedoubler::gfx::D3D12DeviceContext context;
    framedoubler::gfx::DeviceContextDesc contextDesc{};
    contextDesc.enableDebugLayer = kDebugLayerByBuild;
    contextDesc.commandSlotCount = 4;
    framedoubler::Status status = framedoubler::Status::Ok;
    if (!context.initialize(contextDesc, status)) {
        return 6;
    }
    framedoubler::gfx::CommandSlotRing ring;
    if (!ring.initialize(context.device(), context.directQueue(), context.fence(), context.fenceEvent(), 4, status)) {
        context.shutdown();
        return 7;
    }

    // 2. NGX core init with the local identity.
    LocalIdentity identity{};
    if (!loadLocalIdentity(runtimeDir, identity)) {
        ring.shutdown();
        context.shutdown();
        return 7;
    }
    framedoubler::ngx::NgxCoreHost coreHost;
    if (!coreHost.initialize(context.device(), runtimeDir, identity.projectId.c_str(), identity.engineVersion.c_str(), status)) {
        framedoubler::log::error("harness", std::format("create-test: core init failed result={}", framedoubler::ngxResultString(coreHost.initResult())));
        ring.shutdown();
        context.shutdown();
        return 8;
    }

    // 3. Snippet load + caller compatibility + Init_Ext.
    framedoubler::ngx::DlssNrRuntimeAdapter adapter;
    if (!adapter.load(runtimeDir, status) ||
        !adapter.installCallerCompatibility(status)) {
        framedoubler::log::error("harness", std::format("create-test: adapter load/shim failed status={}", framedoubler::statusString(status)));
        adapter.unload();
        coreHost.shutdown();
        ring.shutdown();
        context.shutdown();
        return 9;
    }

    uint64_t result = 0;
    uint32_t sehCode = 0;
    if (!adapter.snippetInitExt(context.device(), runtimeDir, result, sehCode) ||
        result != static_cast<uint64_t>(NVSDK_NGX_Result_Success)) {
        framedoubler::log::error("harness", "create-test: snippet Init_Ext failed");
        adapter.restoreCallerCompatibility();
        adapter.unload();
        coreHost.shutdown();
        ring.shutdown();
        context.shutdown();
        return 10;
    }

    // 4. Create parameters, exactly the Playbook 8.5 table.
    NVSDK_NGX_Parameter* rawParams = coreHost.allocateParameters(status);
    if (rawParams == nullptr) {
        framedoubler::log::error("harness", "create-test: AllocateParameters failed");
        goto teardown_fail;
    }
    {
        framedoubler::ngx::ParameterBlock params(rawParams);
        namespace p = framedoubler::ngx::dlssnr;
        params.setU32(p::kWidth, width);
        params.setU32(p::kHeight, height);
        params.setU32(p::kInputWidth, width);
        params.setU32(p::kInputHeight, height);
        params.setU32(p::kOutputWidth, width);
        params.setU32(p::kOutputHeight, height);
        params.setU32(p::kOutputDotWidth, width);
        params.setU32(p::kOutputDotHeight, height);
        params.setU32(p::kUpscaling, 0);
        params.setF32(p::kScale, 1.0f);
        params.setF32(p::kScalingRatio, 1.0f);
        params.setVoid(p::kComputeScalingRatioCallback,
            reinterpret_cast<void*>(&framedoubler::ngx::DlssNrRuntimeAdapter::scalingRatioCallback));
        params.setI32(p::kHintRenderPreset, 0);
        params.setU32(p::kStdWidth, width);
        params.setU32(p::kStdHeight, height);
        params.setI32(p::kPerfQualityValue, 1); // NVSDK_NGX_PerfQuality_Value_Balanced
        params.setU32(p::kCreationNodeMask, 1);
        params.setU32(p::kVisibilityNodeMask, 1);
        framedoubler::log::info("harness", std::format("create-test: {} create parameters set for {}x{}",
            18, width, height));
    }

    // 5. CreateFeature(18) on a real command list, then execute and wait once.
    {
        NVSDK_NGX_Handle* handle = nullptr;
        ID3D12GraphicsCommandList* list = ring.acquire(0, status);
        if (list == nullptr) {
            goto teardown_fail;
        }
        if (!adapter.snippetCreateFeature(list, rawParams, &handle, result, sehCode)) {
            framedoubler::log::error("harness", std::format("create-test: CreateFeature SEH={} result={}", sehCode, framedoubler::ngxResultString(result)));
            goto teardown_fail;
        }
        if (!ring.submitAndSignal(0)) {
            goto teardown_fail;
        }
        if (!ring.waitIdle()) {
            goto teardown_fail;
        }

        const bool created = result == static_cast<uint64_t>(NVSDK_NGX_Result_Success) && handle != nullptr;
        framedoubler::log::info("harness", std::format("create-test: CreateFeature result={} handle={}",
            framedoubler::ngxResultString(result), handle != nullptr ? "non-null" : "null"));
        if (!created) {
            goto teardown_fail;
        }

        // 6. Reverse-order teardown (Playbook 8.8) and clean-exit report.
        uint64_t releaseResult = 0;
        uint32_t releaseSeh = 0;
        (void)adapter.snippetReleaseFeature(handle, releaseResult, releaseSeh);
        coreHost.destroyParameters(rawParams);
        rawParams = nullptr;
        uint64_t snippetShutdownResult = 0;
        uint32_t snippetShutdownSeh = 0;
        (void)adapter.snippetShutdown1(context.device(), snippetShutdownResult, snippetShutdownSeh);
        adapter.restoreCallerCompatibility();
        adapter.unload();
        ring.shutdown();
        coreHost.shutdown();
        context.shutdown();

        const bool clean = releaseResult == static_cast<uint64_t>(NVSDK_NGX_Result_Success) &&
            snippetShutdownResult == static_cast<uint64_t>(NVSDK_NGX_Result_Success);
        framedoubler::log::info("harness", std::format("create-test: teardown release={} snippetShutdown={}",
            framedoubler::ngxResultString(releaseResult), framedoubler::ngxResultString(snippetShutdownResult)));
        framedoubler::log::info("harness", clean ? "create-test: PASS" : "create-test: FAIL (teardown results)");
        return clean ? 0 : 12;
    }

teardown_fail:
    if (rawParams != nullptr) {
        coreHost.destroyParameters(rawParams);
    }
    adapter.restoreCallerCompatibility();
    adapter.unload();
    ring.shutdown();
    coreHost.shutdown();
    context.shutdown();
    framedoubler::log::error("harness", "create-test: FAIL");
    return 11;
}

int runLoadOnly(const std::wstring& runtimeDir)
{
    // 1. Device context (debug layer follows the build configuration).
#if defined(FRAMEDOUBLER_D3D12_DEBUG)
    constexpr bool kDebugLayerByBuild = true;
#else
    constexpr bool kDebugLayerByBuild = false;
#endif
    framedoubler::gfx::D3D12DeviceContext context;
    framedoubler::gfx::DeviceContextDesc contextDesc{};
    contextDesc.enableDebugLayer = kDebugLayerByBuild;
    contextDesc.commandSlotCount = 4;
    framedoubler::Status status = framedoubler::Status::Ok;
    if (!context.initialize(contextDesc, status)) {
        framedoubler::log::error("harness", std::format("load-only: device context failed status={}", framedoubler::statusString(status)));
        return 6;
    }

    // 2. Local NGX identity (this machine only; not a distribution identity).
    LocalIdentity identity{};
    if (!loadLocalIdentity(runtimeDir, identity)) {
        context.shutdown();
        return 7;
    }

    // 3. Staged snippet identity against the pinned contract.
    const std::wstring dllPath = runtimeDir + L"\\nvngx_dlssnr.dll";
    framedoubler::FileIdentity dllIdentity{};
    framedoubler::IdentityError dllError = framedoubler::IdentityError::None;
    if (!framedoubler::computeFileIdentity(dllPath, dllIdentity, dllError) ||
        dllIdentity.sizeBytes != kExpectedDllSize ||
        dllIdentity.sha256Upper != kExpectedDllSha256 ||
        !dllIdentity.signatureValid ||
        !dllIdentity.signerIsNvidia ||
        dllIdentity.fileVersion != kExpectedDllFileVersion) {
        framedoubler::log::error("harness", std::format("load-only: staged runtime identity mismatch error={}",
            framedoubler::identityErrorString(dllError)));
        context.shutdown();
        return 3;
    }
    framedoubler::log::info("harness", "load-only: staged runtime identity matches the pinned contract");

    // 4. NGX core init (single session for this device).
    framedoubler::ngx::NgxCoreHost coreHost;
    if (!coreHost.initialize(context.device(), runtimeDir, identity.projectId.c_str(), identity.engineVersion.c_str(), status)) {
        framedoubler::log::error("harness", std::format("load-only: core init failed result={} status={}",
            framedoubler::ngxResultString(coreHost.initResult()), framedoubler::statusString(status)));
        context.shutdown();
        return 8;
    }

    // 5. Snippet load + exports.
    framedoubler::ngx::DlssNrRuntimeAdapter adapter;
    if (!adapter.load(runtimeDir, status)) {
        framedoubler::log::error("harness", std::format("load-only: adapter load failed status={}", framedoubler::statusString(status)));
        coreHost.shutdown();
        context.shutdown();
        return 9;
    }

    // 6. Reverse-order teardown: snippet module -> core -> device.
    adapter.unload();
    coreHost.shutdown();
    context.shutdown();
    framedoubler::log::info("harness", "load-only: PASS");
    return 0;
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    std::wstring runtimeDir;
    std::wstring logFile;
    std::wstring runId;
    std::wstring jsonFile;
    std::wstring captureDir;
    uint32_t width = 1920;
    uint32_t height = 1080;
    uint32_t frames = 300;
    uint32_t captureFrame = 0;
    int styleOverride = 0;
    float intensityOverride = 1.0f;
    bool loadOnly = false;
    bool shimTest = false;
    bool createTest = false;
    bool frameLoop = false;
    bool parityCompare = false;
    bool srTest = false;
    for (int i = 1; i < argc; ++i) {
        const std::wstring arg = argv[i];
        if (arg == L"--load-only") {
            loadOnly = true;
        }
        else if (arg == L"--shim-test") {
            shimTest = true;
        }
        else if (arg == L"--create-test") {
            createTest = true;
        }
        else if (arg == L"--parity-compare") {
            parityCompare = true;
        }
        else if (arg == L"--sr-test") {
            srTest = true;
        }
        else if (arg == L"--frames" && i + 1 < argc) {
            frames = static_cast<uint32_t>(wcstoul(argv[++i], nullptr, 10));
            frameLoop = true;
        }
        else if (arg == L"--guidance" && i + 1 < argc) {
            ++i; // zero is the only Phase 1 provider; accepted for CLI parity
        }
        else if (arg == L"--profile" && i + 1 < argc) {
            ++i; // baseline values are compiled in for Phase 1 (P1.6 wires profiles)
        }
        else if (arg == L"--capture-frame" && i + 1 < argc) {
            captureFrame = static_cast<uint32_t>(wcstoul(argv[++i], nullptr, 10));
        }
        else if (arg == L"--capture-dir" && i + 1 < argc) {
            captureDir = argv[++i];
        }
        else if (arg == L"--run-id" && i + 1 < argc) {
            runId = argv[++i];
        }
        else if (arg == L"--json-file" && i + 1 < argc) {
            jsonFile = argv[++i];
        }
        else if (arg == L"--style" && i + 1 < argc) {
            styleOverride = static_cast<int>(wcstol(argv[++i], nullptr, 10));
        }
        else if (arg == L"--intensity" && i + 1 < argc) {
            intensityOverride = wcstof(argv[++i], nullptr);
        }
        else if (arg == L"--runtime-dir" && i + 1 < argc) {
            runtimeDir = argv[++i];
        }
        else if (arg == L"--log-file" && i + 1 < argc) {
            logFile = argv[++i];
        }
        else if (arg == L"--width" && i + 1 < argc) {
            width = static_cast<uint32_t>(wcstoul(argv[++i], nullptr, 10));
        }
        else if (arg == L"--height" && i + 1 < argc) {
            height = static_cast<uint32_t>(wcstoul(argv[++i], nullptr, 10));
        }
    }

    if (!logFile.empty()) {
        (void)framedoubler::Logger::instance().openFile(logFile);
    }

    int exitCode = 0;
    if (shimTest && !runtimeDir.empty()) {
        exitCode = runShimTest(runtimeDir);
    }
    else if (srTest) {
        framedoubler::harness::FrameLoopArgs loopArgs{};
        loopArgs.runtimeDir = runtimeDir;
        loopArgs.runId = runId;
        loopArgs.jsonFile = jsonFile;
        exitCode = framedoubler::harness::runSrTest(loopArgs);
    }
    else if (parityCompare && !runtimeDir.empty()) {
        framedoubler::harness::FrameLoopArgs loopArgs{};
        loopArgs.runtimeDir = runtimeDir;
        loopArgs.width = width;
        loopArgs.height = height;
        loopArgs.frames = frames;
        loopArgs.runId = runId;
        loopArgs.jsonFile = jsonFile;
        loopArgs.captureDir = captureDir;
        exitCode = framedoubler::harness::runParityCompare(loopArgs);
    }
    else if (createTest && !runtimeDir.empty()) {
        exitCode = runCreateTest(runtimeDir, width, height);
    }
    else if ((frameLoop || !jsonFile.empty()) && !runtimeDir.empty()) {
        framedoubler::harness::FrameLoopArgs loopArgs{};
        loopArgs.runtimeDir = runtimeDir;
        loopArgs.width = width;
        loopArgs.height = height;
        loopArgs.frames = frames;
        loopArgs.runId = runId;
        loopArgs.captureFrame = captureFrame;
        loopArgs.captureDir = captureDir;
        loopArgs.styleOverride = styleOverride;
        loopArgs.intensityOverride = intensityOverride;
        loopArgs.jsonFile = jsonFile;
        exitCode = framedoubler::harness::runFrameLoop(loopArgs);
    }
    else if (loadOnly && !runtimeDir.empty()) {
        exitCode = runLoadOnly(runtimeDir);
    }
    else {
        framedoubler::log::info("harness", "no mode selected; use --load-only/--shim-test/--create-test or --frames N --runtime-dir <abs>");
        exitCode = 1;
    }

    framedoubler::Logger::instance().closeFile();
    return exitCode;
}
