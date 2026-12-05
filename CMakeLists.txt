cmake_minimum_required(VERSION 3.24)

project(framedoubler VERSION 3.1.7 LANGUAGES C CXX)

# The Windows runtime needs the resource compiler; Linux does not have one.
if(WIN32)
  enable_language(RC)
endif()
# Shown in the EXE's version resource and in the package name. CMake versions
# must be numeric, so the beta marker lives here instead.
set(FRAMEDOUBLER_DISPLAY_VERSION "${PROJECT_VERSION}" CACHE STRING "Human-readable version string")
# The cache keeps the first value it ever saw, so a release that bumps
# project(VERSION) used to ship an EXE still stamped with the previous display
# string. Re-align it whenever the cached label does not start with the project
# version; an explicit matching label (e.g. "1.4.0beta") is still honoured.
if(NOT FRAMEDOUBLER_DISPLAY_VERSION MATCHES "^${PROJECT_VERSION}")
  message(STATUS "FRAMEDOUBLER_DISPLAY_VERSION ${FRAMEDOUBLER_DISPLAY_VERSION} does not match project ${PROJECT_VERSION}; using ${PROJECT_VERSION}")
  set(FRAMEDOUBLER_DISPLAY_VERSION "${PROJECT_VERSION}" CACHE STRING "Human-readable version string" FORCE)
endif()

# FrameDoubler is Windows only.
if(NOT WIN32)
  message(FATAL_ERROR "FrameDoubler builds on Windows only")
endif()

# Decode the localized compiler output using the current console code page.
# CMake needs UTF-8 internally to write rules.ninja; the generator then emits
# the matching native prefix so Ninja records header dependencies.
if(MSVC AND CMAKE_GENERATOR MATCHES "Ninja")
  set(FRAMEDOUBLER_INCLUDE_PROBE "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/framedoubler-include-probe")
  file(WRITE "${FRAMEDOUBLER_INCLUDE_PROBE}.h" "// Dependency parser probe\n")
  file(WRITE "${FRAMEDOUBLER_INCLUDE_PROBE}.cpp" "#include \"framedoubler-include-probe.h\"\n")
  execute_process(COMMAND "${CMAKE_CXX_COMPILER}" /nologo /utf-8 /showIncludes /c /TP "${FRAMEDOUBLER_INCLUDE_PROBE}.cpp" "/Fo${FRAMEDOUBLER_INCLUDE_PROBE}.obj"
    OUTPUT_VARIABLE FRAMEDOUBLER_INCLUDE_OUTPUT ERROR_VARIABLE FRAMEDOUBLER_INCLUDE_OUTPUT
    RESULT_VARIABLE FRAMEDOUBLER_INCLUDE_RESULT ENCODING AUTO)
  if(NOT FRAMEDOUBLER_INCLUDE_RESULT EQUAL 0 OR NOT FRAMEDOUBLER_INCLUDE_OUTPUT MATCHES "(^|[\r\n])([^\r\n]*: )[ ]*[A-Za-z]:[^\r\n]*framedoubler-include-probe.h")
    message(FATAL_ERROR "Unable to verify MSVC/Ninja header dependency prefix")
  endif()
  set(CMAKE_CL_SHOWINCLUDES_PREFIX "${CMAKE_MATCH_2}")
endif()

# ---------------------------------------------------------------------------
# FrameDoubler cache variables and feature switches (Playbook section 5.1).
# Machine-specific absolute paths are supplied at
# configure time; CMakePresets.json stays free of local paths.
# ---------------------------------------------------------------------------
set(FRAMEDOUBLER_DLSS_SDK_ROOT "" CACHE PATH "NVIDIA DLSS SDK root")
set(FRAMEDOUBLER_NVOF_SDK_ROOT "" CACHE PATH "NVIDIA Optical Flow SDK root")
if(NOT FRAMEDOUBLER_NVOF_SDK_ROOT)
  set(FRAMEDOUBLER_NVOF_CANDIDATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party_local/nvidia/Optical_Flow_SDK_5.0.7")
  if(EXISTS "${FRAMEDOUBLER_NVOF_CANDIDATE}/NvOFInterface/nvOpticalFlowCommon.h")
    set(FRAMEDOUBLER_NVOF_SDK_ROOT "${FRAMEDOUBLER_NVOF_CANDIDATE}")
  endif()
endif()
set(FRAMEDOUBLER_RUNTIME_ROOT "" CACHE PATH "Local NVIDIA runtime root")
set(FRAMEDOUBLER_FFMPEG_ROOT "" CACHE PATH "vcpkg-installed x64-windows root with FFmpeg (player deps)")
option(FRAMEDOUBLER_ENABLE_DEINTERLACE "Enable optional LGPL FFmpeg deinterlacing module" ON)
set(FRAMEDOUBLER_CLIP_TOOLS_ROOT "" CACHE PATH "vcpkg-installed x64-windows root with openh264-enabled FFmpeg (clip tooling only)")

option(FRAMEDOUBLER_ENABLE_EXPERIMENTAL_DLSSNR
  "Enable local-only experimental Feature 18 adapter" OFF)
option(FRAMEDOUBLER_ENABLE_DLSS_SR "Enable public DLSS SR backend" OFF)
option(FRAMEDOUBLER_ENABLE_DLSS_FG "Enable public DLSSG backend" OFF)
option(FRAMEDOUBLER_ENABLE_NVOF "Enable NVIDIA Optical Flow guidance" OFF)
option(FRAMEDOUBLER_ENABLE_D3D12_DEBUG "Enable D3D12 debug layer" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(FrameDoublerWarnings)
include(FrameDoublerShaders)

# NVIDIA's static NGX core shim (nvsdk_ngx_s*.lib) is built against the
# static CRT (MT/MTd); match it for the diagnostic tools that link it.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")


# ---------------------------------------------------------------------------
# Targets grow phase by phase; only what actually compiles is declared.
# ---------------------------------------------------------------------------
add_library(framedoubler_base STATIC
  src/base/Log.cpp
  src/base/PrivateFrameTrace.cpp
  src/base/NgxResult.cpp
  src/base/FileIdentity.cpp
  src/base/InstanceWindow.cpp
  src/base/RuntimePaths.cpp
  src/base/ThunkHook.cpp
  # .cube parsing, the runtime LUT store and named colour looks: low level, no
  # D3D12, shared by the ingest pipeline and the settings/import paths.
  src/engine/ColorLut.cpp
  src/engine/ColorLookStore.cpp
)
framedoubler_apply_warnings(framedoubler_base)
target_compile_options(framedoubler_base PUBLIC /utf-8)
target_compile_features(framedoubler_base PUBLIC cxx_std_20)
target_compile_definitions(framedoubler_base PUBLIC
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_base PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(framedoubler_base PUBLIC bcrypt wintrust crypt32 version)

add_executable(framedoubler_logger_tests tests/unit/LoggerTests.cpp)
target_compile_features(framedoubler_logger_tests PRIVATE cxx_std_20)
target_link_libraries(framedoubler_logger_tests PRIVATE framedoubler_base)

add_executable(framedoubler_instance_recovery_tests tests/unit/InstanceRecoveryTests.cpp)
target_compile_features(framedoubler_instance_recovery_tests PRIVATE cxx_std_20)
target_link_libraries(framedoubler_instance_recovery_tests PRIVATE framedoubler_base user32)
framedoubler_apply_warnings(framedoubler_logger_tests)

add_executable(framedoubler_private_frame_trace_tests tests/unit/PrivateFrameTraceTests.cpp)
target_compile_features(framedoubler_private_frame_trace_tests PRIVATE cxx_std_20)
target_link_libraries(framedoubler_private_frame_trace_tests PRIVATE framedoubler_base)

add_executable(framedoubler_export_timeline_tests tests/unit/ExportTimelineTests.cpp)
target_compile_features(framedoubler_export_timeline_tests PRIVATE cxx_std_20)
target_link_libraries(framedoubler_export_timeline_tests PRIVATE framedoubler_base)
framedoubler_apply_warnings(framedoubler_export_timeline_tests)

add_library(framedoubler_gfx STATIC
  src/gfx/GpuSchedulingPriority.cpp
  src/gfx/NvidiaVrrProfile.cpp
  src/gfx/D3D12DeviceContext.cpp
  src/gfx/CommandSlotRing.cpp
  src/gfx/PresentSink.cpp
)
framedoubler_apply_warnings(framedoubler_gfx)
target_compile_features(framedoubler_gfx PUBLIC cxx_std_20)
target_link_libraries(framedoubler_gfx PUBLIC framedoubler_base d3d12 dxgi dxguid)

# Isolated driver-profile policy/ABI tests: no NGX, media source or graphics device.
add_executable(framedoubler_vrr_profile_tests tests/unit/NvidiaVrrProfileTests.cpp src/gfx/NvidiaVrrProfile.cpp)
target_compile_features(framedoubler_vrr_profile_tests PRIVATE cxx_std_20)
target_include_directories(framedoubler_vrr_profile_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_definitions(framedoubler_vrr_profile_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
framedoubler_apply_warnings(framedoubler_vrr_profile_tests)
if(FRAMEDOUBLER_ENABLE_D3D12_DEBUG)
  target_compile_definitions(framedoubler_gfx PUBLIC FRAMEDOUBLER_D3D12_DEBUG=1)
endif()

# ---------------------------------------------------------------------------
# framedoubler_ngx: NGX core host + local experimental DLSSNR adapter.
# Compiled only with the explicit experimental switch; missing SDK paths are
# a configure-time failure, never a runtime surprise (Playbook 5.1/8.1).
# ---------------------------------------------------------------------------
if(FRAMEDOUBLER_ENABLE_EXPERIMENTAL_DLSSNR)
  if(NOT FRAMEDOUBLER_DLSS_SDK_ROOT OR NOT EXISTS "${FRAMEDOUBLER_DLSS_SDK_ROOT}/include/nvsdk_ngx.h")
    message(FATAL_ERROR "FRAMEDOUBLER_ENABLE_EXPERIMENTAL_DLSSNR requires FRAMEDOUBLER_DLSS_SDK_ROOT pointing at NVIDIA DLSS SDK 310.7 (include/nvsdk_ngx.h missing)")
  endif()
add_library(framedoubler_ngx STATIC
  src/ngx/NgxCoreHost.cpp
  src/ngx/NgxCoreCache.cpp
  src/ngx/DlssNrRuntimeAdapter.cpp
  src/ngx/NvapiLifetime.cpp
  src/ngx/DlssSrBackend.cpp
    src/ngx/VideoSrBackend.cpp
    src/ngx/TrueHdrBackend.cpp
  src/ngx/AnrProvider.cpp
  src/ngx/DlssFgBackend.cpp
  src/ngx/FgCompatibilitySession.cpp
  src/ngx/compat/hde/hde64.c
  src/ngx/AdaMfgUnlock.cpp
  src/ngx/AmpereMfgUnlock.cpp
  src/ngx/MfgUnlockUtil.cpp
  src/ngx/NvapiArchSpoof.cpp
  src/ngx/DlssgTransfusion.cpp
)
  set_source_files_properties(src/ngx/compat/hde/hde64.c PROPERTIES LANGUAGE CXX)
  framedoubler_apply_warnings(framedoubler_ngx)
  target_compile_features(framedoubler_ngx PUBLIC cxx_std_20)
  target_link_libraries(framedoubler_ngx PUBLIC framedoubler_base framedoubler_gfx d3d11)
  target_include_directories(framedoubler_ngx PUBLIC
    "${FRAMEDOUBLER_DLSS_SDK_ROOT}/include")
  # NVIDIA ships the static core shim as MT-Release; the _dbg variants match
  # the MDd debug runtime. Pick per configuration to avoid LNK2038.
  target_link_libraries(framedoubler_ngx PRIVATE
    "$<IF:$<CONFIG:Debug>,${FRAMEDOUBLER_DLSS_SDK_ROOT}/lib/Windows_x86_64/x64/nvsdk_ngx_s_dbg.lib,${FRAMEDOUBLER_DLSS_SDK_ROOT}/lib/Windows_x86_64/x64/nvsdk_ngx_s.lib>")
  target_compile_definitions(framedoubler_ngx PUBLIC
    FRAMEDOUBLER_EXPERIMENTAL_LOCAL_DLSSNR=1 FRAMEDOUBLER_HAS_NGX_CORE_CACHE=1 FRAMEDOUBLER_HAS_PAUSED_NR_RESIDUAL_REUSE=1)

  # Diagnostic: exercises the Ada multi-frame unlock against the local DLSS-G
  # runtime image without involving NGX (works on any NVIDIA adapter).
  add_executable(framedoubler_dlssg_unlock_probe tools/dlssg_unlock_probe/main.cpp)
  target_compile_features(framedoubler_dlssg_unlock_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_dlssg_unlock_probe PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_dlssg_unlock_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_dlssg_unlock_probe PRIVATE framedoubler_ngx)

  # Diagnostic: exercises the RTX 30 (sm_86) Ampere unlock against the local
  # DLSS-G runtime image without involving NGX (works on any NVIDIA adapter).
  add_executable(framedoubler_dlssg_ampere_probe tools/dlssg_ampere_probe/main.cpp)
  target_compile_features(framedoubler_dlssg_ampere_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_dlssg_ampere_probe PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_dlssg_ampere_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_dlssg_ampere_probe PRIVATE framedoubler_ngx)
endif()

add_executable(framedoubler_runtime_probe
  tools/runtime_probe/main.cpp
)

# Dolby/DTS endpoint passthrough capability probe (diagnostic, never shipped).
add_executable(framedoubler_bitstream_probe tools/bitstream_audio_probe/main.cpp)
target_compile_features(framedoubler_bitstream_probe PRIVATE cxx_std_20)
target_compile_options(framedoubler_bitstream_probe PRIVATE /utf-8 /WX-)
target_compile_definitions(framedoubler_bitstream_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
target_link_libraries(framedoubler_bitstream_probe PRIVATE ole32)

# Isolated descriptor/Present diagnosis probe (user directive 2026-09-04 s3).
# No NGX/FFmpeg/NVOF/WASAPI. Uses PresentBlit shaders for cases F/G.
add_executable(framedoubler_descriptor_present_probe
  tools/descriptor_present_probe/main.cpp
)
framedoubler_apply_warnings(framedoubler_descriptor_present_probe)
target_compile_features(framedoubler_descriptor_present_probe PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_descriptor_present_probe PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
  FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
target_link_libraries(framedoubler_descriptor_present_probe PRIVATE d3d12 dxgi)
add_dependencies(framedoubler_descriptor_present_probe framedoubler_shader_present_blit)

# Presentation scaler check (2026-11-18): drives PresentBlit offscreen and
# compares the fine path with a CPU model, the old bilinear blit and a
# Lanczos-3 reference, and times each blit. D3D12 only.
add_executable(framedoubler_present_scaling_tests tests/integration/PresentScalingGpuTests.cpp)
framedoubler_apply_warnings(framedoubler_present_scaling_tests)
target_compile_features(framedoubler_present_scaling_tests PRIVATE cxx_std_20)
target_compile_options(framedoubler_present_scaling_tests PRIVATE /utf-8)
target_compile_definitions(framedoubler_present_scaling_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(framedoubler_present_scaling_tests PRIVATE d3d12 dxgi)
add_dependencies(framedoubler_present_scaling_tests framedoubler_shader_present_blit)
framedoubler_apply_warnings(framedoubler_runtime_probe)
target_compile_features(framedoubler_runtime_probe PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_runtime_probe PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(framedoubler_runtime_probe PRIVATE framedoubler_gfx)

framedoubler_add_compute_shader(framedoubler_shader_parity_encode ParityEncode)
framedoubler_add_compute_shader(framedoubler_shader_parity_decode ParityDecode)
framedoubler_add_compute_shader(framedoubler_shader_hdr_video_sr HdrVideoSrRestore)
framedoubler_add_compute_shader(framedoubler_shader_sr_resolve SrResolve)
framedoubler_add_compute_shader_variant(framedoubler_shader_sr_resolve_2x SrResolve SrResolve2x FRAMEDOUBLER_RESOLVE_2X)
if(FRAMEDOUBLER_ENABLE_EXPERIMENTAL_DLSSNR)
  framedoubler_add_compute_shader(framedoubler_shader_test_pattern GenerateTestPattern)
  add_executable(framedoubler_nr_ampere_tests tests/integration/NrAmpereTests.cpp)
  target_compile_features(framedoubler_nr_ampere_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nr_ampere_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_nr_ampere_tests PRIVATE framedoubler_gfx framedoubler_ngx)
  add_executable(framedoubler_nvapi_lifetime_tests tests/integration/NvapiLifetimeTests.cpp)
  target_compile_features(framedoubler_nvapi_lifetime_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nvapi_lifetime_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_nvapi_lifetime_tests PRIVATE framedoubler_ngx)
  add_executable(framedoubler_nr_harness
    tools/nr_harness/main.cpp
    tools/nr_harness/frame_loop.cpp
    tools/nr_harness/harness_util.cpp
    tools/nr_harness/parity_compare.cpp
    tools/nr_harness/sr_test.cpp
  )
  framedoubler_apply_warnings(framedoubler_nr_harness)
  target_compile_features(framedoubler_nr_harness PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nr_harness PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_link_libraries(framedoubler_nr_harness PRIVATE framedoubler_gfx framedoubler_ngx framedoubler_parity)
  add_dependencies(framedoubler_nr_harness framedoubler_shader_test_pattern
    framedoubler_shader_parity_encode framedoubler_shader_parity_decode)

  # NR stacking probe: several Feature-18 handles on one snippet session.
  add_executable(framedoubler_nr_probe
    tools/nr_probe/main.cpp
    tools/nr_harness/harness_util.cpp
  )
  framedoubler_apply_warnings(framedoubler_nr_probe)
  target_compile_features(framedoubler_nr_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nr_probe PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_link_libraries(framedoubler_nr_probe PRIVATE framedoubler_gfx framedoubler_ngx)

  # Phase 6: DLSSG truth harness + WASAPI audio probe.
  add_executable(framedoubler_fg_harness
    tools/fg_harness/main.cpp
    tools/fg_harness/fg_test.cpp
    tools/fg_harness/audio_test.cpp
    tools/nr_harness/harness_util.cpp
  )
  framedoubler_apply_warnings(framedoubler_fg_harness)
  target_compile_features(framedoubler_fg_harness PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_fg_harness PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_fg_harness PRIVATE framedoubler_gfx framedoubler_ngx ole32 mmdevapi avrt)
endif()

# YUV→RGB shader is shared between the media pipeline and the harness.
framedoubler_add_compute_shader(framedoubler_shader_yuv_to_rgb YuvToLinearRgb)
framedoubler_add_compute_shader_variant(framedoubler_shader_p210_input YuvToLinearRgb P210ToLinearRgb FRAMEDOUBLER_P210)
framedoubler_add_compute_shader(framedoubler_shader_rgb_to_linear RgbToLinear)
framedoubler_add_compute_shader(framedoubler_shader_color_grade ColorGradePass)
# 纹理 / 清晰度 / 去朦胧: block statistics, blur, apply (ColorDetailPass).
framedoubler_add_compute_shader(framedoubler_shader_color_detail_reduce ColorDetailReduce)
framedoubler_add_compute_shader(framedoubler_shader_color_detail_blur ColorDetailBlur)
framedoubler_add_compute_shader(framedoubler_shader_color_detail_apply ColorDetailApply)
framedoubler_add_compute_shader(framedoubler_shader_yuy2_to_linear Yuy2ToLinear)
framedoubler_add_compute_shader(framedoubler_shader_packed_capture PackedCaptureToLinear)
framedoubler_add_compute_shader_variant(framedoubler_shader_y210_input PackedCaptureToLinear Y210ToLinearRgb FRAMEDOUBLER_Y210)
add_dependencies(framedoubler_shader_rgb_to_linear framedoubler_shader_yuy2_to_linear)
# ScaleBlit: working frame -> swapchain backbuffer (Phase 6 present path).
framedoubler_add_compute_shader(framedoubler_shader_scale_blit ScaleBlit)
framedoubler_add_nis_shaders(framedoubler_shader_nis)
enable_testing()

add_subdirectory(tests/hdmi-bitstream)
add_subdirectory(tests/screenshot-alpha)
framedoubler_add_compute_shader(framedoubler_shader_effect_exclusion EffectExclusion)
# Live HUD Lock (ported from PushFPS, GPL-3.0-or-later): per-pixel HUD mask and compose.
framedoubler_add_compute_shader(framedoubler_shader_hud_lock_update HudLockUpdate)
framedoubler_add_compute_shader(framedoubler_shader_hud_lock_dynamic HudLockDynamic)
framedoubler_add_compute_shader(framedoubler_shader_hud_lock_fill HudLockFill)
framedoubler_add_compute_shader(framedoubler_shader_hud_lock_compose HudLockCompose)
# FrameDoubler (todo P3-2): PushFPS's HUD lock pass with the still rule, used by the graph.
framedoubler_add_compute_shader(framedoubler_shader_fd_hud_lock_update FdHudLockUpdate)
framedoubler_add_compute_shader(framedoubler_shader_fd_hud_lock_compose FdHudLockCompose)
framedoubler_add_compute_shader(framedoubler_shader_fd_overlay FdOverlay)
framedoubler_add_compute_shader(framedoubler_shader_fd_overlay_fill FdOverlayFill)
framedoubler_add_compute_shader(framedoubler_shader_fd_overlay_compose FdOverlayCompose)
framedoubler_add_compute_shader(framedoubler_shader_fd_canvas_convert FdCanvasConvert)
framedoubler_add_compute_shader(framedoubler_shader_fd_compare_raw FdCompareRaw)
framedoubler_add_compute_shader(framedoubler_shader_fd_compare_vertical FdCompareVertical)
framedoubler_add_compute_shader(framedoubler_shader_fd_compare_sbs FdCompareSideBySide)
framedoubler_add_compute_shader(framedoubler_shader_fd_compare_overlay FdCompareOverlay)
framedoubler_add_compute_shader(framedoubler_shader_fd_ambient_down FdAmbientDown)
framedoubler_add_compute_shader(framedoubler_shader_fd_ambient_blur FdAmbientBlur)
framedoubler_add_compute_shader(framedoubler_shader_fd_hud_still FdHudStill)
framedoubler_add_compute_shader(framedoubler_shader_hud_protect_motion HudProtectMotion)
framedoubler_add_compute_shader(framedoubler_shader_hud_protect_detect HudProtectDetect)
framedoubler_add_compute_shader(framedoubler_shader_hud_protect_repair HudProtectRepair)
framedoubler_add_compute_shader(framedoubler_shader_hud_protect_flow HudProtectFlow)
framedoubler_add_compute_shader(framedoubler_shader_hud_protect_compose HudProtectCompose)
framedoubler_add_compute_shader(framedoubler_shader_fg_anti_flicker_reduce_real FgAntiFlickerReduceReal)
framedoubler_add_compute_shader(framedoubler_shader_fg_anti_flicker_usm_reduce FgAntiFlickerUsmReduce)
framedoubler_add_compute_shader(framedoubler_shader_fg_anti_flicker_conserve FgAntiFlickerConserve)
# Nv12Upload: byte buffer -> luma/chroma planes (copy-free upload path).
framedoubler_add_compute_shader(framedoubler_shader_nv12_upload Nv12Upload)
# PresentBlit: fullscreen-triangle pixel blit onto flip-model back buffers.
framedoubler_add_graphics_shader_pair(framedoubler_shader_present_blit PresentBlit)
framedoubler_add_graphics_shader_pair(framedoubler_shader_fullscreen_frame_stats FullscreenFrameStats)
framedoubler_add_compute_shader(framedoubler_shader_hdr_coverage HdrCurveCoverage)
# NvofDensify: SHORT2 S10.5 raw flow -> workingExtent float2 + confidence.
framedoubler_add_compute_shader(framedoubler_shader_nvof_densify NvofDensify)
framedoubler_add_compute_shader(framedoubler_shader_nr_downsample NrDownsample)
framedoubler_add_compute_shader(framedoubler_shader_nr_downsample_encode NrDownsampleEncode)
framedoubler_add_compute_shader_variant(framedoubler_shader_nr_downsample_encode_2x NrDownsampleEncode NrDownsampleEncode2x FRAMEDOUBLER_RESOLVE_2X)
framedoubler_add_compute_shader(framedoubler_shader_nr_residual NrResidualComposite)
framedoubler_add_compute_shader(framedoubler_shader_nr_temporal NrTemporal)
# Stage-5 output stabiliser (anti-flicker, default off).
framedoubler_add_compute_shader(framedoubler_shader_nr_hold NrHold)
# NR inference reuse (realtime preview only, default off).
framedoubler_add_compute_shader(framedoubler_shader_nr_reuse_compose NrReuseCompose)
framedoubler_add_compute_shader(framedoubler_shader_nr_reuse_warp NrReuseWarp)
framedoubler_add_compute_shader(framedoubler_shader_flow_adapt FlowAdapt)
framedoubler_add_compute_shader(framedoubler_shader_flow_refine FlowRefine)
framedoubler_add_compute_shader(framedoubler_shader_flow_fill FlowFill)
# VfgShotChange: per-pair shot-change test for VFG (replaces the SDK's automatic one).
framedoubler_add_compute_shader(framedoubler_shader_vfg_shot_change VfgShotChange)
framedoubler_add_compute_shader(framedoubler_shader_rgb_nv12 RgbToNv12)
framedoubler_add_compute_shader_variant(framedoubler_shader_rgb_nv12_oriented RgbToNv12 RgbToNv12Oriented FRAMEDOUBLER_OUTPUT_ORIENTATION)

# ---------------------------------------------------------------------------
# framedoubler_parity: RenoDX-equivalent codec reference (CPU golden + shaders later).
# The CPU reference has no D3D12 dependency, so it builds unconditionally.
# ---------------------------------------------------------------------------
add_library(framedoubler_parity STATIC
  src/parity/RenoDxParityCodec.cpp
)
framedoubler_apply_warnings(framedoubler_parity)
target_compile_features(framedoubler_parity PUBLIC cxx_std_20)
target_link_libraries(framedoubler_parity PUBLIC framedoubler_base)

add_executable(framedoubler_parity_tests
  tests/unit/ParityCpuReference.cpp
)
framedoubler_apply_warnings(framedoubler_parity_tests)
target_compile_features(framedoubler_parity_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_parity_tests PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(framedoubler_parity_tests PRIVATE framedoubler_parity)

add_executable(framedoubler_unified_tests
  tests/unit/UnifiedContractTests.cpp
)
framedoubler_apply_warnings(framedoubler_unified_tests)
target_compile_features(framedoubler_unified_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_unified_tests PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_unified_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(framedoubler_unified_tests PRIVATE d3d12 framedoubler_gfx framedoubler_ngx)

# Guidance product library (Playbook R3/R4): providers produce the unified
# GuidanceFrame. First real member: ZeroGuidanceProvider (honest fallback).
# NvofGuidanceProvider moves in from player_probe during R3.2.
add_library(framedoubler_guidance STATIC
  src/guidance/ZeroGuidanceProvider.cpp
)
framedoubler_apply_warnings(framedoubler_guidance)
target_compile_options(framedoubler_guidance PRIVATE /WX-)
target_compile_features(framedoubler_guidance PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_guidance PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_guidance PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(framedoubler_guidance PUBLIC framedoubler_pipeline framedoubler_gfx framedoubler_base d3d12 dxgi dxguid)

add_executable(framedoubler_guidance_tests
  tests/integration/GuidanceProviderTests.cpp
)
framedoubler_apply_warnings(framedoubler_guidance_tests)
target_compile_options(framedoubler_guidance_tests PRIVATE /WX-)
target_compile_features(framedoubler_guidance_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_guidance_tests PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_guidance_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(framedoubler_guidance_tests PRIVATE framedoubler_guidance)

# Pipeline product library (Playbook R2/R3): data contracts + reset coordinator.
# Grows in R3 as the real GPU graph migrates out of the probes.
add_library(framedoubler_pipeline STATIC
  src/pipeline/ResetCoordinator.cpp
  src/pipeline/ColorGradeTables.cpp
  src/pipeline/ColorGradeInstance.cpp
  src/pipeline/ColorDetailPass.cpp
  src/pipeline/AntiAliasPass.cpp
  src/pipeline/SmaaLookupTables.cpp
  src/pipeline/NrInstance.cpp
  src/pipeline/VfgBackend.cpp
  src/pipeline/VfgAmpereCompat.cpp
  src/pipeline/VfxSrBackend.cpp
)
framedoubler_apply_warnings(framedoubler_pipeline)
# FFmpeg/NVOF headers are third-party: /WX stays off for this target.
target_compile_options(framedoubler_pipeline PRIVATE /WX-)
target_compile_features(framedoubler_pipeline PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_pipeline PUBLIC
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
  FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
target_include_directories(framedoubler_pipeline PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
set(FRAMEDOUBLER_CUDA_DRIVER_INCLUDE_DIR "" CACHE PATH "External CUDA driver headers for native VFG (never vendored)")
if(EXISTS "${FRAMEDOUBLER_CUDA_DRIVER_INCLUDE_DIR}/cuda.h")
  target_include_directories(framedoubler_pipeline PRIVATE "${FRAMEDOUBLER_CUDA_DRIVER_INCLUDE_DIR}")
  target_compile_definitions(framedoubler_pipeline PRIVATE FRAMEDOUBLER_HAVE_CUDA_DRIVER_HEADERS=1)
endif()
target_link_libraries(framedoubler_pipeline PUBLIC framedoubler_base framedoubler_gfx d3d12 dxgi dxguid d3dcompiler)
add_dependencies(framedoubler_pipeline framedoubler_shader_color_grade framedoubler_shader_color_detail_reduce framedoubler_shader_color_detail_blur framedoubler_shader_color_detail_apply)
# Spatial anti-aliasing (#53): FXAA / SMAA / MLAA ported from SAOG0721/Magpie
# d687997 (source credits are in the shaders). Quality tiers of one
# source are separate .dxil variants.
framedoubler_add_compute_shader(framedoubler_shader_video_denoise VideoDenoise)
add_dependencies(framedoubler_pipeline framedoubler_shader_video_denoise)
framedoubler_add_compute_shader(framedoubler_shader_aa_luma AaLuma)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_fxaa3 AaFxaa AaFxaa3 FXAA_PRESET=3)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_fxaa4 AaFxaa AaFxaa4 FXAA_PRESET=4)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_fxaa5 AaFxaa AaFxaa5 FXAA_PRESET=5)
framedoubler_add_compute_shader(framedoubler_shader_aa_smaa_edges AaSmaaEdges)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_smaa_weights_low AaSmaaWeights AaSmaaWeightsLow SMAA_PRESET_LOW)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_smaa_weights_medium AaSmaaWeights AaSmaaWeightsMedium SMAA_PRESET_MEDIUM)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_smaa_weights_high AaSmaaWeights AaSmaaWeightsHigh SMAA_PRESET_HIGH)
framedoubler_add_compute_shader_variant(framedoubler_shader_aa_smaa_weights_ultra AaSmaaWeights AaSmaaWeightsUltra SMAA_PRESET_ULTRA)
framedoubler_add_compute_shader(framedoubler_shader_aa_smaa_blend AaSmaaBlend)
framedoubler_add_compute_shader(framedoubler_shader_aa_temporal AaTemporalResolve)
framedoubler_add_compute_shader(framedoubler_shader_aa_mlaa_edges AaMlaaEdges)
framedoubler_add_compute_shader(framedoubler_shader_aa_mlaa_counts AaMlaaCounts)
framedoubler_add_compute_shader(framedoubler_shader_aa_mlaa_blend AaMlaaBlend)
# DLAA in HDR: adds the input's out-of-BT.709 part back to the DLSS result.
framedoubler_add_compute_shader(framedoubler_shader_dlaa_hdr_restore DlaaHdrRestore)
add_dependencies(framedoubler_pipeline framedoubler_shader_aa_luma framedoubler_shader_aa_fxaa3 framedoubler_shader_aa_fxaa4 framedoubler_shader_aa_fxaa5
  framedoubler_shader_aa_smaa_edges framedoubler_shader_aa_smaa_weights_low framedoubler_shader_aa_smaa_weights_medium
  framedoubler_shader_aa_smaa_weights_high framedoubler_shader_aa_smaa_weights_ultra framedoubler_shader_aa_smaa_blend framedoubler_shader_aa_temporal
  framedoubler_shader_aa_mlaa_edges framedoubler_shader_aa_mlaa_counts framedoubler_shader_aa_mlaa_blend framedoubler_shader_dlaa_hdr_restore)

# Header-only PCM gain checks do not need audio hardware, Qt or GPU runtimes.
add_executable(framedoubler_audio_gain_tests tests/unit/AudioGainTests.cpp)
target_compile_features(framedoubler_audio_gain_tests PRIVATE cxx_std_20)
target_include_directories(framedoubler_audio_gain_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
framedoubler_apply_warnings(framedoubler_audio_gain_tests)

add_executable(framedoubler_pipeline_tests
  tests/unit/PipelineContractTests.cpp
)
framedoubler_apply_warnings(framedoubler_pipeline_tests)
target_compile_features(framedoubler_pipeline_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_pipeline_tests PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_pipeline_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(framedoubler_pipeline_tests PRIVATE framedoubler_pipeline)
add_executable(framedoubler_vfg_gpu_tests tests/integration/VfgGpuTests.cpp)
target_compile_features(framedoubler_vfg_gpu_tests PRIVATE cxx_std_20)
target_link_libraries(framedoubler_vfg_gpu_tests PRIVATE framedoubler_pipeline)
add_executable(framedoubler_vfg_ampere_tests tests/unit/VfgAmpereTests.cpp)
target_compile_features(framedoubler_vfg_ampere_tests PRIVATE cxx_std_20)
target_compile_options(framedoubler_vfg_ampere_tests PRIVATE /utf-8)
target_link_libraries(framedoubler_vfg_ampere_tests PRIVATE framedoubler_pipeline)

add_executable(framedoubler_scene_tests
  tests/unit/SceneCadenceTests.cpp
  src/core/SceneCadenceAnalyzer.cpp
)
framedoubler_apply_warnings(framedoubler_scene_tests)
target_compile_features(framedoubler_scene_tests PRIVATE cxx_std_20)
target_compile_definitions(framedoubler_scene_tests PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(framedoubler_scene_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Standalone scene analyzer tool (phase5 gate expects framedoubler_scene_analyzer.exe).
if(FRAMEDOUBLER_FFMPEG_ROOT AND EXISTS "${FRAMEDOUBLER_FFMPEG_ROOT}/include/libavformat/avformat.h")
  add_executable(framedoubler_scene_analyzer
    tools/scene_analyzer/main.cpp
    src/core/SceneCadenceAnalyzer.cpp
  )
  framedoubler_apply_warnings(framedoubler_scene_analyzer)
  target_compile_options(framedoubler_scene_analyzer PRIVATE /WX-)
  target_compile_features(framedoubler_scene_analyzer PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_scene_analyzer PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_scene_analyzer PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_scene_analyzer PRIVATE framedoubler_media framedoubler_base)
endif()

# NVOF probe tool (phase5 gate expects framedoubler_nvof_probe.exe).
set(FRAMEDOUBLER_NVOF_SDK_ROOT "" CACHE PATH "NVIDIA Optical Flow SDK root")
if(FRAMEDOUBLER_NVOF_SDK_ROOT AND EXISTS "${FRAMEDOUBLER_NVOF_SDK_ROOT}/NvOFInterface/nvOpticalFlowCommon.h")
  # Reusable NVOF D3D12 session (Phase 6 motion guidance for DLSSG).
  add_library(framedoubler_nvof STATIC src/ngx/NvOfSession.cpp)
  framedoubler_apply_warnings(framedoubler_nvof)
  target_compile_features(framedoubler_nvof PUBLIC cxx_std_20)
  target_include_directories(framedoubler_nvof PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    "${FRAMEDOUBLER_NVOF_SDK_ROOT}/NvOFInterface"
    "${FRAMEDOUBLER_NVOF_SDK_ROOT}/Common/NvOFBase")
  target_link_libraries(framedoubler_nvof PUBLIC framedoubler_base framedoubler_gfx)

  add_executable(framedoubler_nvof_probe tools/nvof_probe/main.cpp)

  # s9-A3: table-driven null-argument fault injection for NvOfSession.
  add_executable(framedoubler_nvof_fault_inject tools/nvof_fault_inject/main.cpp)
  framedoubler_apply_warnings(framedoubler_nvof_fault_inject)
  target_compile_options(framedoubler_nvof_fault_inject PRIVATE /WX-)
  target_compile_features(framedoubler_nvof_fault_inject PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nvof_fault_inject PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_nvof_fault_inject PRIVATE framedoubler_gfx framedoubler_nvof)
  framedoubler_apply_warnings(framedoubler_nvof_probe)
  target_compile_options(framedoubler_nvof_probe PRIVATE /WX-)
  target_compile_features(framedoubler_nvof_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_nvof_probe PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_nvof_probe PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    "${FRAMEDOUBLER_NVOF_SDK_ROOT}/NvOFInterface"
    "${FRAMEDOUBLER_NVOF_SDK_ROOT}/Common/NvOFBase")
  target_link_libraries(framedoubler_nvof_probe PRIVATE framedoubler_gfx framedoubler_base)
endif()

# Resolve FFmpeg before any consumer, including the shared enhancement graph.
if(FRAMEDOUBLER_FFMPEG_ROOT AND EXISTS "${FRAMEDOUBLER_FFMPEG_ROOT}/include/libavformat/avformat.h")
  list(APPEND CMAKE_MODULE_PATH "${FRAMEDOUBLER_FFMPEG_ROOT}/share/ffmpeg")
  find_package(FFMPEG REQUIRED)
endif()

# EnhanceGraph (the real GPU chain) needs the NGX + NVOF backends; wire it
# into framedoubler_pipeline only when both exist so bare contract builds still work.
if(TARGET framedoubler_ngx AND TARGET framedoubler_nvof AND FRAMEDOUBLER_FFMPEG_ROOT)
  target_sources(framedoubler_pipeline PRIVATE src/pipeline/EnhanceGraph.cpp src/pipeline/NisScaler.cpp src/pipeline/HudLock.cpp src/pipeline/FdHudLock.cpp src/pipeline/FdOverlayPass.cpp src/pipeline/HudProtect.cpp src/pipeline/FgAntiFlicker.cpp src/pipeline/NrTemporalPass.cpp src/pipeline/NrHoldPass.cpp src/pipeline/NrReusePass.cpp src/core/SceneCadenceAnalyzer.cpp)
  add_dependencies(framedoubler_pipeline framedoubler_shader_fd_overlay framedoubler_shader_fd_overlay_fill framedoubler_shader_fd_overlay_compose)
  target_include_directories(framedoubler_pipeline PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_pipeline PRIVATE framedoubler_ngx framedoubler_nvof ${FFMPEG_LIBRARIES})
  add_dependencies(framedoubler_pipeline
    framedoubler_shader_yuv_to_rgb framedoubler_shader_rgb_to_linear framedoubler_shader_parity_encode
    framedoubler_shader_parity_decode framedoubler_shader_scale_blit framedoubler_shader_nis
    framedoubler_shader_nv12_upload framedoubler_shader_nvof_densify framedoubler_shader_packed_capture framedoubler_shader_p210_input framedoubler_shader_y210_input)
endif()

# ---------------------------------------------------------------------------
# framedoubler_media: FFmpeg demux/decode (Phase 3). Links only the Playbook 3.4
# dependency set from the pinned vcpkg install.
# ---------------------------------------------------------------------------
if(FRAMEDOUBLER_FFMPEG_ROOT AND EXISTS "${FRAMEDOUBLER_FFMPEG_ROOT}/include/libavformat/avformat.h")
  add_library(framedoubler_media STATIC
    src/media/FFmpegDemuxer.cpp
    src/media/DemuxSession.cpp
    src/media/FFmpegVideoDecoder.cpp
    src/media/FFmpegDeinterlacer.cpp
    src/media/FfmpegLog.cpp
  )
  framedoubler_apply_warnings(framedoubler_media)
  # FFmpeg headers are third-party; /WX stays off for this target
  # (Playbook 5.3: never let third-party headers block the build).
  target_compile_options(framedoubler_media PRIVATE /WX-)
  target_compile_features(framedoubler_media PUBLIC cxx_std_20)
  # d3d11: the HEVC hardware path decodes on a private D3D11VA device and shares
  # the surfaces with the D3D12 graph as NT handles.
  target_link_libraries(framedoubler_media PUBLIC framedoubler_base framedoubler_gfx d3d11 bcrypt winhttp)
  if(FRAMEDOUBLER_ENABLE_DEINTERLACE)
    if(NOT EXISTS "${FRAMEDOUBLER_FFMPEG_ROOT}/include/libavfilter/avfilter.h")
      message(FATAL_ERROR "Deinterlacing requires the filter prefix; run scripts/ffmpeg/build-deinterlace-module.py and set FRAMEDOUBLER_FFMPEG_ROOT to its prefix (or explicitly disable FRAMEDOUBLER_ENABLE_DEINTERLACE).")
    endif()
    target_compile_definitions(framedoubler_media PRIVATE FRAMEDOUBLER_ENABLE_DEINTERLACE=1)
    # A reused build tree may retain FFMPEG_INCLUDE_DIRS from the pre-filter
    # prefix. Compile against the prefix whose filter headers we just checked.
    target_include_directories(framedoubler_media BEFORE PRIVATE "${FRAMEDOUBLER_FFMPEG_ROOT}/include")
  endif()
  target_include_directories(framedoubler_media PUBLIC ${FFMPEG_INCLUDE_DIRS})
  target_link_directories(framedoubler_media PUBLIC ${FFMPEG_LIBRARY_DIRS})
  target_link_libraries(framedoubler_media PUBLIC ${FFMPEG_LIBRARIES})
  # libdovi (MIT): parses the RPU payload itself, including streams whose RPU sits
  # in the enhancement layer with no dovi_config record for FFmpeg to follow.
  option(FRAMEDOUBLER_ENABLE_LIBDOVI "Parse Dolby Vision RPU carried in enhancement-layer streams" ON)
  set(FRAMEDOUBLER_LIBDOVI_ROOT "" CACHE PATH "External libdovi prefix; binaries/SDK stay outside source Git")
  if(FRAMEDOUBLER_ENABLE_LIBDOVI)
    find_path(FRAMEDOUBLER_LIBDOVI_INCLUDE libdovi/rpu_parser.h HINTS "${FRAMEDOUBLER_LIBDOVI_ROOT}/include")
    find_library(FRAMEDOUBLER_LIBDOVI_LIBRARY NAMES dolby_vision.dll dovi libdovi HINTS "${FRAMEDOUBLER_LIBDOVI_ROOT}/lib")
    find_file(FRAMEDOUBLER_LIBDOVI_RUNTIME NAMES dolby_vision.dll dovi.dll libdovi.dll HINTS "${FRAMEDOUBLER_LIBDOVI_ROOT}/bin")
    if(NOT FRAMEDOUBLER_LIBDOVI_INCLUDE OR NOT FRAMEDOUBLER_LIBDOVI_LIBRARY OR NOT FRAMEDOUBLER_LIBDOVI_RUNTIME)
      message(FATAL_ERROR "libdovi enabled: provide FRAMEDOUBLER_LIBDOVI_ROOT with matching include/lib/bin; see docs/PR_INTEGRATION_PLAN_2026-11-18.md. Explicitly disable FRAMEDOUBLER_ENABLE_LIBDOVI only for a reduced developer build.")
    endif()
    add_library(framedoubler_libdovi INTERFACE)
    target_include_directories(framedoubler_libdovi INTERFACE "${FRAMEDOUBLER_LIBDOVI_INCLUDE}")
    # Keep link.exe response files free of non-ANSI dependency paths.
    configure_file("${FRAMEDOUBLER_LIBDOVI_LIBRARY}" "${CMAKE_CURRENT_BINARY_DIR}/framedoubler-libdovi.lib" COPYONLY)
    target_link_libraries(framedoubler_libdovi INTERFACE "${CMAKE_CURRENT_BINARY_DIR}/framedoubler-libdovi.lib")
    target_compile_definitions(framedoubler_libdovi INTERFACE FRAMEDOUBLER_HAVE_LIBDOVI=1)
    target_link_libraries(framedoubler_media PUBLIC framedoubler_libdovi)
    message(STATUS "libdovi external runtime: ${FRAMEDOUBLER_LIBDOVI_RUNTIME}")
  endif()

  add_executable(framedoubler_media_probe
    tools/media_probe/main.cpp
    tools/nr_harness/harness_util.cpp
  )
  framedoubler_apply_warnings(framedoubler_media_probe)
  target_compile_options(framedoubler_media_probe PRIVATE /WX-)
  target_compile_features(framedoubler_media_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_media_probe PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_link_libraries(framedoubler_media_probe PRIVATE framedoubler_media framedoubler_gfx framedoubler_ngx framedoubler_parity psapi)
  add_dependencies(framedoubler_media_probe framedoubler_shader_yuv_to_rgb)

  # framedoubler_sinks: product output sinks (Playbook R3). First member is the
  # WASAPI audio sink extracted verbatim from player_probe; D3D12PresentSink
  # currently lives in framedoubler_gfx and moves here when the migration completes.
  include(FetchContent)
  FetchContent_Declare(libwebp
    URL https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz
    URL_HASH SHA256=e4ab7009bf0629fd11982d4c2aa83964cf244cffba7347ecd39019a9e38c4564
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  block()
    set(BUILD_SHARED_LIBS OFF)
    foreach(component ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO LIBWEBPMUX WEBPMUX EXTRAS)
      set(WEBP_BUILD_${component} OFF)
    endforeach()
    FetchContent_MakeAvailable(libwebp)
  endblock()

  add_library(framedoubler_sinks STATIC
    src/sink/WasapiAudioSink.cpp
    src/sink/SoundProfile.cpp
    src/sink/CaptureAudioSession.cpp
    src/sink/CaptureAudioDsp.cpp
    src/sink/BitstreamAudio.cpp
    src/sink/BitstreamAudioSink.cpp
    src/sink/HdmiBitstreamOutput.cpp
    src/sink/Iec61937Burst.cpp
    src/sink/ImageExportSink.cpp
    src/sink/ScreenshotExport.cpp
    src/sink/NvencD3D12Encoder.cpp
    src/sink/NvencLiveEncoder.cpp
    src/sink/MfVideoEncoder.cpp
    src/sink/RecordingAudioTap.cpp
    src/sink/VideoEncoderFactory.cpp
  )
  framedoubler_apply_warnings(framedoubler_sinks)
  target_compile_options(framedoubler_sinks PRIVATE /WX-)
  target_compile_features(framedoubler_sinks PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_sinks PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  set_source_files_properties(src/sink/HdmiBitstreamOutput.cpp PROPERTIES COMPILE_DEFINITIONS FRAMEDOUBLER_HDMI_BITSTREAM_DIAGNOSTICS)
  target_include_directories(framedoubler_sinks PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_include_directories(framedoubler_sinks PRIVATE ${FFMPEG_INCLUDE_DIRS})
  set(FRAMEDOUBLER_NVENC_HEADERS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party_local/nvidia/nv-codec-headers-13.0" CACHE PATH "NVENC 13.0 ABI headers (nv-codec-headers n13.0.19.0)")
  if(NOT EXISTS "${FRAMEDOUBLER_NVENC_HEADERS_ROOT}/include/ffnvcodec/nvEncodeAPI.h")
    message(FATAL_ERROR "Stage nv-codec-headers n13.0.19.0 at FRAMEDOUBLER_NVENC_HEADERS_ROOT (https://github.com/FFmpeg/nv-codec-headers)")
  endif()
  target_include_directories(framedoubler_sinks PRIVATE "${FRAMEDOUBLER_NVENC_HEADERS_ROOT}/include")
  target_compile_definitions(framedoubler_sinks PRIVATE FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  add_dependencies(framedoubler_sinks framedoubler_shader_rgb_nv12 framedoubler_shader_rgb_nv12_oriented)
  # framedoubler_media: AudioPipeline reads packets from the shared network demux session (#48).
  target_link_libraries(framedoubler_sinks PUBLIC framedoubler_base framedoubler_gfx framedoubler_media ole32 windowscodecs mmdevapi avrt mfplat mfuuid mf)
  add_subdirectory(third_party/soundtouch EXCLUDE_FROM_ALL)
  target_link_libraries(framedoubler_sinks PRIVATE ${FFMPEG_LIBRARIES} framedoubler_soundtouch webp)
  if(FFMPEG_INCLUDE_DIRS)
    target_include_directories(framedoubler_sinks PRIVATE ${FFMPEG_INCLUDE_DIRS})
  endif()

  # framedoubler_sources: product input sources (Playbook R3/R7). MediaFileSource
  # composes framedoubler_media; no second decode implementation exists.
  add_dependencies(framedoubler_pipeline framedoubler_shader_effect_exclusion framedoubler_shader_hud_lock_update framedoubler_shader_hud_lock_dynamic framedoubler_shader_hud_lock_fill framedoubler_shader_hud_lock_compose framedoubler_shader_fd_hud_lock_update framedoubler_shader_fd_hud_lock_compose framedoubler_shader_fd_hud_still framedoubler_shader_hud_protect_motion framedoubler_shader_hud_protect_detect framedoubler_shader_hud_protect_repair framedoubler_shader_hud_protect_flow framedoubler_shader_hud_protect_compose framedoubler_shader_fg_anti_flicker_reduce_real framedoubler_shader_fg_anti_flicker_usm_reduce framedoubler_shader_fg_anti_flicker_conserve framedoubler_shader_sr_resolve framedoubler_shader_sr_resolve_2x framedoubler_shader_nr_downsample framedoubler_shader_nr_downsample_encode framedoubler_shader_nr_downsample_encode_2x framedoubler_shader_nr_residual framedoubler_shader_nr_temporal framedoubler_shader_nr_hold framedoubler_shader_nr_reuse_compose framedoubler_shader_nr_reuse_warp framedoubler_shader_flow_adapt framedoubler_shader_flow_refine framedoubler_shader_flow_fill framedoubler_shader_vfg_shot_change)
  add_library(framedoubler_sources STATIC
    src/source/NativeCaptureSink.cpp
    src/source/MediaFileSource.cpp
    src/source/CaptureCardSource.cpp
    src/source/DeckLinkCapture.cpp
    src/source/DeckLinkDriver.cpp
    src/source/ElgatoHdrControl.cpp
    src/source/VirtualDesktop.cpp
    src/source/AverMediaAudioSwitch.cpp
    src/source/AverMediaVendorAudio.cpp
    src/source/AverMediaAudioCarrier.cpp
    src/source/AverMediaDolby.cpp
    src/source/CaptureCompressedDecoder.cpp
    src/source/WasapiAudioInput.cpp
    src/source/MagewellCapture.cpp
  )
  framedoubler_apply_warnings(framedoubler_sources)
  # Optional external DeckLink SDK. Generate the official COM ABI outside the
  # source tree; Desktop Video supplies the installed COM server at run time.
  set(FRAMEDOUBLER_DECKLINK_SDK_DIR "" CACHE PATH "External DeckLink SDK Win IDL directory")
  if(FRAMEDOUBLER_DECKLINK_SDK_DIR AND NOT EXISTS "${FRAMEDOUBLER_DECKLINK_SDK_DIR}/DeckLinkAPI.idl")
    message(FATAL_ERROR "FRAMEDOUBLER_DECKLINK_SDK_DIR must contain the external Win DeckLinkAPI.idl")
  endif()
  if(FRAMEDOUBLER_DECKLINK_SDK_DIR AND EXISTS "${FRAMEDOUBLER_DECKLINK_SDK_DIR}/DeckLinkAPI.idl")
    find_program(FRAMEDOUBLER_MIDL_EXECUTABLE midl REQUIRED)
    set(FRAMEDOUBLER_DECKLINK_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/decklink-generated")
    file(MAKE_DIRECTORY "${FRAMEDOUBLER_DECKLINK_GENERATED}")
    file(GLOB FRAMEDOUBLER_DECKLINK_IDL_DEPENDS "${FRAMEDOUBLER_DECKLINK_SDK_DIR}/*.idl")
    add_custom_command(OUTPUT "${FRAMEDOUBLER_DECKLINK_GENERATED}/DeckLinkAPI_h.h"
      COMMAND "${FRAMEDOUBLER_MIDL_EXECUTABLE}" /nologo /env x64 /I "${FRAMEDOUBLER_DECKLINK_SDK_DIR}"
        /out "${FRAMEDOUBLER_DECKLINK_GENERATED}" /h DeckLinkAPI_h.h
        /iid DeckLinkAPI_i.c /tlb DeckLinkAPI.tlb /client none /server none
        "${FRAMEDOUBLER_DECKLINK_SDK_DIR}/DeckLinkAPI.idl"
      DEPENDS ${FRAMEDOUBLER_DECKLINK_IDL_DEPENDS} VERBATIM)
    add_custom_target(framedoubler_decklink_abi DEPENDS "${FRAMEDOUBLER_DECKLINK_GENERATED}/DeckLinkAPI_h.h")
    add_dependencies(framedoubler_sources framedoubler_decklink_abi)
    set_source_files_properties(src/source/DeckLinkDriver.cpp PROPERTIES
      COMPILE_DEFINITIONS FRAMEDOUBLER_HAS_DECKLINK=1 INCLUDE_DIRECTORIES "${FRAMEDOUBLER_DECKLINK_GENERATED}")
    message(STATUS "DeckLink native capture ABI: ${FRAMEDOUBLER_DECKLINK_SDK_DIR}")
  else()
    set_source_files_properties(src/source/DeckLinkDriver.cpp PROPERTIES COMPILE_DEFINITIONS FRAMEDOUBLER_HAS_DECKLINK=0)
    message(STATUS "DeckLink native capture: no SDK configured (DirectShow remains available)")
  endif()
  # Magewell Pro Capture low-latency video: compiled against the vendor SDK headers when
  # FRAMEDOUBLER_MAGEWELL_SDK_DIR points at them (kept outside the source tree); LibMWCapture.dll is
  # loaded at run time. Without the headers the feature reports itself unavailable.
  set(FRAMEDOUBLER_MAGEWELL_SDK_DIR "" CACHE PATH "MWCapture SDK root containing Include/LibMWCapture")
  if(FRAMEDOUBLER_MAGEWELL_SDK_DIR AND EXISTS "${FRAMEDOUBLER_MAGEWELL_SDK_DIR}/Include/LibMWCapture/MWCapture.h")
    set_source_files_properties(src/source/MagewellCapture.cpp PROPERTIES
      COMPILE_DEFINITIONS FRAMEDOUBLER_HAS_MAGEWELL=1
      INCLUDE_DIRECTORIES "${FRAMEDOUBLER_MAGEWELL_SDK_DIR}/Include;${FRAMEDOUBLER_MAGEWELL_SDK_DIR}/Include/LibMWCapture")
    message(STATUS "Magewell SDK headers: ${FRAMEDOUBLER_MAGEWELL_SDK_DIR}")
  endif()
  target_compile_options(framedoubler_sources PRIVATE /WX-)
  target_compile_features(framedoubler_sources PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_sources PUBLIC framedoubler_sinks)
  target_compile_definitions(framedoubler_sources PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_sources PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_sources PUBLIC framedoubler_pipeline framedoubler_media framedoubler_base)
  target_link_libraries(framedoubler_sources PRIVATE ${FFMPEG_LIBRARIES} strmiids ole32 oleaut32 d3d12 dxgi cfgmgr32)
  # Matching FFmpeg imports and external libdovi propagate through framedoubler_media.
  target_link_libraries(framedoubler_sources PRIVATE d3d11 windowsapp dwmapi)




  add_executable(framedoubler_source_tests
    tests/integration/MediaFileSourceTests.cpp
  )
  framedoubler_apply_warnings(framedoubler_source_tests)
  target_compile_options(framedoubler_source_tests PRIVATE /WX-)
  target_compile_features(framedoubler_source_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_source_tests PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_source_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_source_tests PRIVATE framedoubler_sources)

  add_executable(framedoubler_capture_tests tests/integration/CaptureSourceTests.cpp)
  add_executable(framedoubler_network_interlace_tests tests/integration/NetworkInterlaceTests.cpp)
  target_compile_features(framedoubler_network_interlace_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_network_interlace_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_network_interlace_tests PRIVATE framedoubler_engine)
  # #48: shared demux session, reconnect, buffering, damaged-data tolerance (tests/network).
  add_executable(framedoubler_decklink_tests tests/unit/DeckLinkCaptureTests.cpp)
  target_compile_features(framedoubler_decklink_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_decklink_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_decklink_tests PRIVATE framedoubler_sources)
  add_executable(framedoubler_wasapi_input_tests tests/integration/WasapiInputTests.cpp)
  target_compile_features(framedoubler_wasapi_input_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_wasapi_input_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_wasapi_input_tests PRIVATE framedoubler_sources)
  target_compile_features(framedoubler_capture_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_capture_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_capture_tests PRIVATE framedoubler_sources)

  add_executable(framedoubler_live_timing_tests tests/unit/LivePresentationTimingTests.cpp)
  target_compile_features(framedoubler_live_timing_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_live_timing_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_live_timing_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

  # Frame pacing repair and the adaptive multiplier (ported from PushFPS): header-only logic.
  add_executable(framedoubler_frame_pacing_repair_tests tests/unit/FramePacingRepairTests.cpp)
  target_compile_features(framedoubler_frame_pacing_repair_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_frame_pacing_repair_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_frame_pacing_repair_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_adaptive_fg_multiplier_tests tests/unit/AdaptiveFgMultiplierTests.cpp)
  target_compile_features(framedoubler_adaptive_fg_multiplier_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_adaptive_fg_multiplier_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_adaptive_fg_multiplier_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_adaptive_fg_multiplier_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_adaptive_fg_multiplier_tests PRIVATE framedoubler_base framedoubler_engine ${FFMPEG_LIBRARIES})
  # Live HUD Lock on a real D3D12 device (ported from PushFPS).
  add_executable(framedoubler_hud_lock_gpu_tests tests/integration/HudLockGpuTests.cpp)
  target_compile_features(framedoubler_hud_lock_gpu_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_hud_lock_gpu_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_hud_lock_gpu_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_hud_lock_gpu_tests PRIVATE framedoubler_pipeline d3d12 dxgi)
  add_dependencies(framedoubler_hud_lock_gpu_tests framedoubler_shader_hud_lock_update framedoubler_shader_hud_lock_compose)
  add_executable(framedoubler_fg_anti_flicker_gpu_tests tests/integration/FgAntiFlickerGpuTests.cpp)
  target_compile_features(framedoubler_fg_anti_flicker_gpu_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_fg_anti_flicker_gpu_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_fg_anti_flicker_gpu_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_fg_anti_flicker_gpu_tests PRIVATE framedoubler_pipeline d3d12 dxgi)
  add_dependencies(framedoubler_fg_anti_flicker_gpu_tests framedoubler_shader_fg_anti_flicker_reduce_real framedoubler_shader_fg_anti_flicker_usm_reduce framedoubler_shader_fg_anti_flicker_conserve)
  # NVENC recording tuning (two-pass, psycho-visual AQ; options from PushFPS).
  add_executable(framedoubler_nvenc_tuning_tests tests/integration/NvencTuningTests.cpp)
  target_compile_features(framedoubler_nvenc_tuning_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nvenc_tuning_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_nvenc_tuning_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(framedoubler_nvenc_tuning_tests PRIVATE framedoubler_sinks framedoubler_base d3d12 dxgi)
  add_executable(framedoubler_repair_contract_tests tests/unit/RepairContractTests.cpp)
  add_executable(framedoubler_screenshot_combination_tests tests/integration/ScreenshotCombinationTests.cpp)
  target_link_libraries(framedoubler_screenshot_combination_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_screenshot_combination_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_repair_contract_tests PRIVATE framedoubler_base framedoubler_engine ${FFMPEG_LIBRARIES})
  # This suite keeps many EnhancementSettings copies and P5 RPU blobs alive at once;
  # the default 1 MiB stack overflowed after the 2.0.7 test/struct growth (verified: it
  # completes with a larger stack). Same remedy the other suites already use.
  target_link_options(framedoubler_repair_contract_tests PRIVATE /STACK:33554432)

  target_compile_features(framedoubler_repair_contract_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_repair_contract_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_repair_contract_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  # main() holds hundreds of 8 KB EnhancementSettings copies; the 1 MB default stack overflowed partway (2.1.0).
  target_link_options(framedoubler_repair_contract_tests PRIVATE /STACK:33554432)

  add_executable(framedoubler_repair_parameter_tests tests/integration/RepairParameterTests.cpp)
  add_executable(framedoubler_image_dimension_tests tests/integration/ImageDimensionTests.cpp)
  add_executable(framedoubler_capture_color_probe tools/capture_color_probe/main.cpp)
  add_executable(framedoubler_capture_copy_bench tools/capture_copy_bench/main.cpp)
  target_compile_features(framedoubler_capture_copy_bench PRIVATE cxx_std_20)
  target_compile_options(framedoubler_capture_copy_bench PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_capture_copy_bench PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_capture_copy_bench PRIVATE framedoubler_engine)
  add_executable(framedoubler_decode_profile_probe tools/decode_profile_probe/main.cpp)
  target_compile_features(framedoubler_decode_profile_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_decode_profile_probe PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_decode_profile_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_decode_profile_probe PRIVATE d3d12 dxgi dxguid)
  # Custom (Dolby Vision profile 5): runs the shipped YuvToLinearRgb.dxil over a
  # decoded frame with the player's own root constants and dumps the working
  # signal, so the profile-5 colour conversion can be diffed against an
  # independent reference decode instead of being taken on trust.
  add_executable(framedoubler_dovi_p5_probe tools/dovi_p5_probe/main.cpp)
  target_compile_features(framedoubler_dovi_p5_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_dovi_p5_probe PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_dovi_p5_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE
    FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_include_directories(framedoubler_dovi_p5_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_dovi_p5_probe PRIVATE d3d12 dxgi dxguid ${FFMPEG_LIBRARIES})
  add_dependencies(framedoubler_dovi_p5_probe framedoubler_shader_yuv_to_rgb)
# Everything that touches media headers (NetworkInput, Dovi, the audio tests) needs these.
# Upstream relies on its own build environment exporting them; we add them globally.
include_directories(${FFMPEG_INCLUDE_DIRS})

  add_executable(framedoubler_capture_color_tests tests/unit/CaptureColorContractTests.cpp)
  add_executable(framedoubler_capture_format_selection_tests tests/unit/CaptureFormatSelectionTests.cpp)
  target_compile_features(framedoubler_capture_format_selection_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_capture_format_selection_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_capture_format_selection_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_definitions(framedoubler_capture_format_selection_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_capture_format_selection_tests PRIVATE ole32 strmiids)
  add_executable(framedoubler_presentation_worker_tests tests/unit/LiveGpuSchedulerTests.cpp)
  add_executable(framedoubler_async_display_query_tests tests/unit/AsyncDisplayQueryTests.cpp)
  add_executable(framedoubler_tearing_detector_tests tests/unit/TearingDetectorTests.cpp)
  target_compile_features(framedoubler_tearing_detector_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_tearing_detector_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_compile_features(framedoubler_async_display_query_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_async_display_query_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_async_display_query_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_presentation_worker_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_presentation_worker_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_presentation_worker_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_realtime_preview_tests tests/unit/RealtimePreviewSchedulingTests.cpp)
  target_compile_features(framedoubler_realtime_preview_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_realtime_preview_tests PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_realtime_preview_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  # Its headers carry UTF-8 Chinese literals (CaptureBuffer.h, EnhancementSettings.h).
  target_compile_options(framedoubler_realtime_preview_tests PRIVATE /utf-8)
  add_executable(framedoubler_live_presentation_tests tests/integration/LivePresentationTests.cpp)
  # wmain holds many PlayerSnapshot locals; the default 1 MiB stack overflowed at entry.
  target_link_options(framedoubler_live_presentation_tests PRIVATE /STACK:8388608)
  add_executable(framedoubler_hdr_display_state_tests tests/unit/HdrDisplayStateTests.cpp)
  target_compile_features(framedoubler_hdr_display_state_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_hdr_display_state_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_hdr_display_state_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_nr_runtime_switch_tests tests/integration/NrRuntimeSwitchTests.cpp)
  target_compile_features(framedoubler_nr_runtime_switch_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_runtime_switch_tests PRIVATE framedoubler_engine)

  add_executable(framedoubler_nr_model_settings_tests tests/unit/NrModelSettingsTests.cpp)
  target_compile_features(framedoubler_nr_model_settings_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_model_settings_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_model_settings_tests PRIVATE framedoubler_engine)
  target_link_options(framedoubler_nr_model_settings_tests PRIVATE /STACK:33554432)
  if(FRAMEDOUBLER_ENABLE_LIBDOVI)
    add_executable(framedoubler_libdovi_bridge_tests tests/unit/LibDoviBridgeTests.cpp)
    target_compile_features(framedoubler_libdovi_bridge_tests PRIVATE cxx_std_20)
    target_include_directories(framedoubler_libdovi_bridge_tests PRIVATE include ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(framedoubler_libdovi_bridge_tests PRIVATE framedoubler_libdovi ${FFMPEG_LIBRARIES})
  endif()
  add_executable(framedoubler_buffering_gate_tests tests/unit/BufferingGateTests.cpp)
  target_compile_features(framedoubler_buffering_gate_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_buffering_gate_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_buffering_gate_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_audio_timeline_tests tests/integration/AudioTimelineTests.cpp)
  target_include_directories(framedoubler_audio_timeline_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_features(framedoubler_audio_timeline_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_audio_timeline_tests PRIVATE framedoubler_sinks)
  add_executable(framedoubler_capture_audio_tests tests/integration/CaptureAudioTests.cpp)
  add_test(NAME framedoubler_capture_audio_hdmi_branch COMMAND framedoubler_capture_audio_tests --hdmi-branch)
  add_test(NAME framedoubler_capture_audio_bitstream_reservation COMMAND framedoubler_capture_audio_tests --bitstream-reservation)
  set_tests_properties(framedoubler_capture_audio_hdmi_branch framedoubler_capture_audio_bitstream_reservation PROPERTIES SKIP_RETURN_CODE 77)
  target_include_directories(framedoubler_capture_audio_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  add_executable(framedoubler_avermedia_switch_tests tests/unit/AverMediaAudioSwitchTests.cpp)
  target_compile_features(framedoubler_avermedia_switch_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_avermedia_switch_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_avermedia_switch_tests PRIVATE framedoubler_sources)
  add_executable(framedoubler_avermedia_carrier_tests tests/unit/AverMediaCarrierTests.cpp)
  target_compile_features(framedoubler_avermedia_carrier_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_carrier_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_carrier_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_include_directories(framedoubler_avermedia_carrier_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  add_test(NAME framedoubler_avermedia_carrier COMMAND framedoubler_avermedia_carrier_tests)
  add_executable(framedoubler_avermedia_dolby_tests tests/unit/AverMediaDolbyTests.cpp)
  target_compile_features(framedoubler_avermedia_dolby_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_dolby_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_dolby_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_include_directories(framedoubler_avermedia_dolby_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_avermedia_dolby_tests PRIVATE framedoubler_sources ${FFMPEG_LIBRARIES})
  add_test(NAME framedoubler_avermedia_dolby COMMAND framedoubler_avermedia_dolby_tests)
  target_link_libraries(framedoubler_avermedia_carrier_tests PRIVATE framedoubler_sources ${FFMPEG_LIBRARIES})
  add_library(framedoubler_avermedia_fake_vendor SHARED tests/fixtures/FakeAverMediaVendor.cpp tests/fixtures/FakeAverMediaVendor.def)
  target_compile_features(framedoubler_avermedia_fake_vendor PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_fake_vendor PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_fake_vendor PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_include_directories(framedoubler_avermedia_fake_vendor PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_avermedia_fake_vendor PRIVATE ole32)
  add_library(framedoubler_avermedia_fake_missing SHARED tests/fixtures/FakeAverMediaVendor.cpp tests/fixtures/FakeAverMediaVendorMissing.def)
  target_compile_features(framedoubler_avermedia_fake_missing PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_fake_missing PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_fake_missing PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_include_directories(framedoubler_avermedia_fake_missing PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_avermedia_fake_missing PRIVATE ole32)
  add_executable(framedoubler_avermedia_vendor_tests tests/unit/AverMediaVendorAudioTests.cpp)
  target_compile_features(framedoubler_avermedia_vendor_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_vendor_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_vendor_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_avermedia_vendor_tests PRIVATE framedoubler_sources)
  foreach(sdk_variant IN ITEMS Full NoGet NoSet)
    string(TOLOWER ${sdk_variant} sdk_variant_lower)
    set(sdk_target framedoubler_avermedia_fake_sdk_${sdk_variant_lower})
    add_library(${sdk_target} SHARED tests/fixtures/FakeAverMediaSdk.cpp tests/fixtures/FakeAverMediaSdk${sdk_variant}.def)
    target_compile_features(${sdk_target} PRIVATE cxx_std_20)
    target_compile_definitions(${sdk_target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  endforeach()
  add_executable(framedoubler_avermedia_passthrough_tests tests/unit/AverMediaPassthroughTests.cpp)
  target_compile_features(framedoubler_avermedia_passthrough_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_avermedia_passthrough_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_avermedia_passthrough_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_avermedia_passthrough_tests PRIVATE framedoubler_sources)
  add_executable(framedoubler_iec61937_probe_tests tests/unit/Iec61937ProbeTests.cpp)
  target_compile_features(framedoubler_iec61937_probe_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_iec61937_probe_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_iec61937_probe_tests PRIVATE framedoubler_sinks)
  if(FRAMEDOUBLER_FFMPEG_ROOT AND EXISTS "${FRAMEDOUBLER_FFMPEG_ROOT}/include/libavcodec/avcodec.h")
    add_executable(framedoubler_bitstream_audio_test tools/bitstream_audio_test/main.cpp)
    target_compile_features(framedoubler_bitstream_audio_test PRIVATE cxx_std_20)
    target_compile_options(framedoubler_bitstream_audio_test PRIVATE /utf-8 /WX-)
    target_compile_definitions(framedoubler_bitstream_audio_test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
    target_include_directories(framedoubler_bitstream_audio_test PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(framedoubler_bitstream_audio_test PRIVATE framedoubler_sinks framedoubler_base ${FFMPEG_LIBRARIES})
  endif()
  add_executable(framedoubler_audio_waveform_tests tests/integration/AudioWaveformTests.cpp)
  target_compile_features(framedoubler_audio_waveform_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_audio_waveform_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_audio_waveform_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_audio_waveform_tests PRIVATE framedoubler_sinks ${FFMPEG_LIBRARIES})
  target_compile_features(framedoubler_capture_audio_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_capture_audio_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_capture_audio_tests PRIVATE framedoubler_sinks)
  target_compile_features(framedoubler_live_presentation_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_live_presentation_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_fg_admission_tests tests/integration/FgAdmissionTests.cpp)
  target_compile_features(framedoubler_fg_admission_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_fg_admission_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_fg_admission_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_capture_color_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_capture_color_tests PRIVATE framedoubler_sources)
  add_executable(framedoubler_capture_startup_tests tests/unit/CaptureStartupTests.cpp)
  target_compile_features(framedoubler_capture_startup_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_capture_startup_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_capture_startup_tests PRIVATE framedoubler_sources ole32)
  add_executable(framedoubler_capture_compressed_tests tests/unit/CaptureCompressedDecoderTests.cpp)
  target_compile_features(framedoubler_capture_compressed_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_capture_compressed_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_capture_compressed_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_capture_compressed_tests PRIVATE framedoubler_sources framedoubler_gfx ${FFMPEG_LIBRARIES})
  add_executable(framedoubler_magewell_probe tools/magewell_probe/main.cpp)
  target_compile_features(framedoubler_magewell_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_magewell_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(framedoubler_magewell_probe PRIVATE framedoubler_sources)
  add_executable(framedoubler_magewell_frame_pump_tests tests/unit/MagewellFramePumpTests.cpp)
  target_compile_features(framedoubler_magewell_frame_pump_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_magewell_frame_pump_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/source)
  add_executable(framedoubler_stream_decode_bench tools/stream_decode_bench/main.cpp)
  target_compile_features(framedoubler_stream_decode_bench PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_stream_decode_bench PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_include_directories(framedoubler_stream_decode_bench PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_stream_decode_bench PRIVATE framedoubler_sources ${FFMPEG_LIBRARIES} d3d12 dxgi)
  add_executable(framedoubler_yuy2_color_tests tests/integration/Yuy2ColorTests.cpp)
  target_compile_features(framedoubler_yuy2_color_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_yuy2_color_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_capture_color_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_capture_color_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_capture_color_probe PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_image_dimension_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_image_dimension_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_image_dimension_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_image_dimension_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_preview_geometry_tests tests/integration/PreviewGeometryTests.cpp)
  add_executable(framedoubler_present_sink_lifecycle_tests tests/perf/PresentSinkLifecycleTests.cpp)
  target_compile_features(framedoubler_present_sink_lifecycle_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_present_sink_lifecycle_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_present_sink_lifecycle_tests PRIVATE framedoubler_gfx user32)
  add_executable(framedoubler_settings_transaction_tests tests/integration/SettingsTransactionTests.cpp)
  target_compile_features(framedoubler_settings_transaction_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_settings_transaction_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_capture_cadence_fg_tests tests/integration/CaptureCadenceFgTests.cpp)
  target_compile_features(framedoubler_capture_cadence_fg_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_capture_cadence_fg_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_sr_quality_tests tests/integration/SrQualityTests.cpp)
  target_compile_features(framedoubler_sr_quality_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_sr_quality_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_preview_geometry_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_preview_geometry_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_preview_geometry_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_preview_geometry_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_repair_parameter_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_repair_parameter_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_repair_parameter_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_repair_parameter_tests PRIVATE framedoubler_pipeline framedoubler_sinks framedoubler_nvof)
  add_executable(framedoubler_repair_fg_tests tests/integration/RepairFgTests.cpp)
  add_executable(framedoubler_export_frame_pool_tests tests/integration/ExportFramePoolTests.cpp)
  add_executable(framedoubler_export_worker_failure_tests tests/integration/ExportWorkerFailureTests.cpp)
  add_executable(framedoubler_export_workflow_tests tests/integration/ExportWorkflowTests.cpp)
  target_compile_features(framedoubler_export_workflow_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_export_workflow_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_export_workflow_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_export_queue_tests tests/unit/ExportQueueTests.cpp)
  target_compile_features(framedoubler_export_queue_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_export_queue_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_export_queue_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_export_worker_failure_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_export_worker_failure_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_fg_lifecycle_tests tests/integration/FgLifecycleTests.cpp)
  add_executable(framedoubler_fg_settings_tests tests/integration/FgSettingsTests.cpp)
  add_executable(framedoubler_fg_sustained_tests tests/integration/FgSustainedTests.cpp)
  target_compile_features(framedoubler_fg_sustained_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_fg_sustained_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_fg_presentation_tests tests/integration/FgPresentationTests.cpp)
  target_compile_features(framedoubler_fg_presentation_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_fg_presentation_tests PRIVATE FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_fg_presentation_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_player_tracks_tests tests/integration/PlayerTracksTests.cpp)
  add_executable(framedoubler_scheduling_chain_tests tests/integration/SchedulingChainTests.cpp)
  add_executable(framedoubler_capture_latency_tests tests/integration/CaptureLatencyComparisonTests.cpp)
  target_compile_features(framedoubler_capture_latency_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_capture_latency_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_capture_latency_tests PRIVATE framedoubler_engine)
  add_dependencies(framedoubler_capture_latency_tests framedoubler_shader_present_blit)
  add_executable(framedoubler_presentation_pacing_tests tests/integration/PresentationPacingTests.cpp)
  target_compile_features(framedoubler_presentation_pacing_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_presentation_pacing_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_presentation_pacing_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_scheduling_chain_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_scheduling_chain_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_player_tracks_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_player_tracks_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_audio_track_output_tests tests/integration/AudioTrackOutputTests.cpp)
  add_executable(framedoubler_audio_playback_rate_tests tests/integration/AudioPlaybackRateTests.cpp)
  target_compile_features(framedoubler_audio_playback_rate_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_audio_playback_rate_tests PRIVATE framedoubler_sinks)
  target_compile_features(framedoubler_audio_track_output_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_audio_track_output_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_fg_settings_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_fg_settings_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_fg_lifecycle_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_fg_lifecycle_tests PRIVATE FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_fg_lifecycle_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_export_frame_pool_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_export_frame_pool_tests PRIVATE FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_export_frame_pool_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_motion_validation_tests tests/integration/MotionValidationTests.cpp)
  add_executable(framedoubler_depth_response_tests tests/integration/DepthResponseTests.cpp)
  add_executable(framedoubler_srfg_depth_tests tests/integration/SrFgDepthResponseTests.cpp)
  target_compile_features(framedoubler_srfg_depth_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_srfg_depth_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_srfg_depth_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_srfg_depth_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_fg_motion_boundary_tests tests/integration/FgMotionBoundaryTests.cpp)
  target_compile_features(framedoubler_fg_motion_boundary_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fg_motion_boundary_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_fg_motion_boundary_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_fg_motion_boundary_tests PRIVATE framedoubler_engine)
  # Qt 6.8.3 is staged under deps/ (the user allowed the latest Qt). The probe is
# opt-in so a normal product build never depends on Qt being present.
option(FRAMEDOUBLER_BUILD_QML_UI "Build the QML front end" OFF)
if(FRAMEDOUBLER_BUILD_QML_UI)
  find_package(Qt6 6.8 QUIET COMPONENTS Core Gui Qml Quick QuickControls2 Widgets Network)
endif()

# The QML bridge. It is engine code (no QML files), so it compiles into a
# separate small library rather than into framedoubler_engine: the product build must
# never depend on Qt being installed.
if(FRAMEDOUBLER_BUILD_QML_UI AND Qt6_FOUND)
  add_library(framedoubler_update_checker STATIC src/ui/UpdateChecker.cpp include/framedoubler/ui/UpdateChecker.h
    src/ui/FdAppUpdate.cpp include/framedoubler/ui/FdAppUpdate.h)   # FrameDoubler's own updater (2026-11-27)
  set_target_properties(framedoubler_update_checker PROPERTIES AUTOMOC ON)
  target_compile_features(framedoubler_update_checker PUBLIC cxx_std_20)
  target_compile_options(framedoubler_update_checker PRIVATE /utf-8)
  target_include_directories(framedoubler_update_checker PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_update_checker PUBLIC Qt6::Core Qt6::Gui Qt6::Network)
  add_library(framedoubler_qml_bridge STATIC src/ui/QmlExportQueueModel.cpp include/framedoubler/ui/QmlExportQueueModel.h src/ui/QmlPlayerBridge.cpp src/ui/ThumbnailProvider.cpp
    src/ui/FilePreview.cpp include/framedoubler/ui/FilePreview.h
    src/ui/PlaylistModel.cpp include/framedoubler/ui/PlaylistModel.h
    src/ui/GameCover.cpp src/ui/GameCover.h
    src/ui/TranslationAssets.cpp src/ui/TranslationAssets.h
    include/framedoubler/ui/QmlPlayerBridge.h include/framedoubler/ui/ThumbnailProvider.h
    # Custom: the start-up format badge, same layered-window construction.
    src/media/FormatBadgeWindow.cpp)
  # AUTOMOC: QmlPlayerBridge declares Q_OBJECT, so its meta-object has to be
  # generated. Without this the library links but every signal is unresolved.
  # Keep bridge domains explicit: no source glob or duplicate runtime state.
  target_sources(framedoubler_qml_bridge PRIVATE
    src/ui/NvidiaVrrProfileController.cpp
    include/framedoubler/ui/NvidiaVrrProfileController.h
    src/ui/bridge/Hardware.cpp
    src/ui/bridge/Status.cpp
    src/ui/bridge/FrameGeneration.cpp
    src/ui/bridge/Colour.cpp
    src/ui/bridge/Preferences.cpp
    src/ui/bridge/RuntimeInstall.cpp
    src/ui/bridge/DesktopShortcut.cpp
    src/ui/bridge/FdPorts.cpp
    src/ui/bridge/CaptureDiagnostics.cpp
    src/ui/bridge/Capture.cpp
    src/ui/bridge/VirtualCaptureAudioSetup.cpp
    src/ui/bridge/VirtualCaptureAudioSetup.h
    src/ui/bridge/Export.cpp
    src/ui/bridge/Playback.cpp
    src/ui/bridge/Enhancement.cpp
    src/ui/bridge/Chain.cpp
    src/ui/bridge/Recording.cpp
    src/ui/bridge/View.cpp
    src/ui/QmlPlayerBridge_p.h)
  set_target_properties(framedoubler_qml_bridge PROPERTIES AUTOMOC ON)
  # Interface language (UiLanguage.h): its own small library so the streaming models,
  # which are tested without the player, translate their messages too.
  add_library(framedoubler_ui_i18n STATIC src/ui/UiLanguage.cpp include/framedoubler/ui/UiLanguage.h)
  target_compile_features(framedoubler_ui_i18n PUBLIC cxx_std_20)
  target_compile_options(framedoubler_ui_i18n PRIVATE /utf-8)
  target_include_directories(framedoubler_ui_i18n PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_ui_i18n PUBLIC framedoubler_base Qt6::Core)
  target_link_libraries(framedoubler_qml_bridge PUBLIC framedoubler_ui_i18n framedoubler_update_checker)
  add_executable(framedoubler_ui_i18n_tests tests/unit/UiLanguageTests.cpp)
  target_compile_options(framedoubler_ui_i18n_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_ui_i18n_tests PRIVATE framedoubler_ui_i18n)
  qt_add_resources(framedoubler_ui_i18n_tests "framedoubler_i18n_tests" PREFIX "/i18n" BASE "${CMAKE_CURRENT_SOURCE_DIR}/i18n" FILES i18n/catalog.json)
  target_compile_features(framedoubler_qml_bridge PRIVATE cxx_std_20)
  target_include_directories(framedoubler_qml_bridge PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${CMAKE_CURRENT_SOURCE_DIR}/src ${FFMPEG_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/apps/framedoubler/ui)
  # Widgets is needed only for QFileDialog: the native file picker is the one
  # piece of the old shell worth keeping, and its own dialog is what users
  # expect from a desktop app. No QWidget UI is created.
  target_link_libraries(framedoubler_qml_bridge PUBLIC framedoubler_engine Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::Network PRIVATE shell32 ole32 oleaut32 uuid uiautomationcore iphlpapi ws2_32 ${FFMPEG_LIBRARIES})
  add_executable(framedoubler_playlist_tests tests/unit/PlaylistModelTests.cpp src/ui/PlaylistModel.cpp include/framedoubler/ui/PlaylistModel.h)
  set_target_properties(framedoubler_playlist_tests PROPERTIES AUTOMOC ON)
  target_compile_features(framedoubler_playlist_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_playlist_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_playlist_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_playlist_tests PRIVATE Qt6::Core)
  find_package(Qt6 COMPONENTS Test)
  if(TARGET Qt6::Test)
    add_executable(framedoubler_audio_volume_bridge_tests tests/integration/AudioVolumeBridgeTests.cpp)
    target_compile_features(framedoubler_audio_volume_bridge_tests PRIVATE cxx_std_20)
    target_compile_options(framedoubler_audio_volume_bridge_tests PRIVATE /utf-8)
    target_link_options(framedoubler_audio_volume_bridge_tests PRIVATE /STACK:8388608)
    target_link_libraries(framedoubler_audio_volume_bridge_tests PRIVATE framedoubler_qml_bridge Qt6::Test)
    add_executable(framedoubler_update_checker_tests tests/unit/UpdateCheckerTests.cpp)
    set_target_properties(framedoubler_update_checker_tests PROPERTIES AUTOMOC ON)
    target_compile_options(framedoubler_update_checker_tests PRIVATE /utf-8)
    target_link_libraries(framedoubler_update_checker_tests PRIVATE framedoubler_update_checker Qt6::Test)
  endif()
  # FRAMEDOUBLER_DISPLAY_VERSION is the human-readable version the app reports; it is
  # the same value the resource file uses, so the UI cannot drift from it.
  target_compile_definitions(framedoubler_qml_bridge PRIVATE FRAMEDOUBLER_DISPLAY_VERSION="${FRAMEDOUBLER_DISPLAY_VERSION}")
  # The QML module is deployed as plain files next to the executable rather
  # than compiled into a resource: the qmldir-based module keeps the .qml
  # editable in a build tree, which matters while the interface is still being
  # worked on. A packaged release can switch to compiling them in.
  # WIN32: a GUI subsystem binary. Without it a console window follows the app
  # around, which is not what a player should look like. Diagnostics still reach
  # the log file through the logger.
  add_executable(framedoubler_qml_ui WIN32 apps/framedoubler-qml/main.cpp apps/framedoubler-qml/ProfileInstance.cpp apps/framedoubler-qml/TrayMenu.cpp
    src/ui/QmlDataDirectory.cpp src/ui/QmlDiskCache.cpp)
  # FrameDoubler (user request 2026-11-27): the program runs as FrameDoubler.exe, in a development build too; the
  # target keeps FrameDoubler's name for the build scripts.
  set_target_properties(framedoubler_qml_ui PROPERTIES OUTPUT_NAME FrameDoubler)
  if(FRAMEDOUBLER_ENABLE_LIBDOVI)
    add_custom_target(framedoubler_libdovi_runtime ALL
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${FRAMEDOUBLER_LIBDOVI_RUNTIME}" "$<TARGET_FILE_DIR:framedoubler_qml_ui>")
    add_dependencies(framedoubler_qml_ui framedoubler_libdovi_runtime)
  endif()
  # The QML copy is its own always-run step rather than a POST_BUILD of the link:
  # its two long E:/项目 paths on the link statement pushed that command past
  # CMake's response-file threshold, and link.exe reads response files in the
  # ANSI code page (the UTF-8 Qt library paths then fail to open).
  add_custom_target(framedoubler_qml_files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/qml ${CMAKE_CURRENT_BINARY_DIR}/qml
    COMMENT "Copying QML")
  add_dependencies(framedoubler_qml_ui framedoubler_qml_files)
  # Interface translations (设置 → 界面语言): one catalog, compiled in so a package
  # cannot ship without it. scripts/i18n/ builds it from the source strings.
  qt_add_resources(framedoubler_qml_ui "framedoubler_i18n" PREFIX "/i18n" BASE "${CMAKE_CURRENT_SOURCE_DIR}/i18n" FILES i18n/catalog.json)
  qt_add_resources(framedoubler_qml_ui "framedoubler_fonts" PREFIX "/fonts" BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts"
    FILES assets/fonts/PretendardVariable.ttf)
  qt_add_resources(framedoubler_qml_ui "framedoubler_tray" PREFIX "/tray" BASE "${CMAKE_CURRENT_SOURCE_DIR}/assets/icons/tray"
    FILES assets/icons/tray/window.svg assets/icons/tray/flash.svg assets/icons/tray/copy.svg
          assets/icons/tray/sparkle.svg assets/icons/tray/globe.svg assets/icons/tray/power.svg)
  set(FRAMEDOUBLER_VB_CABLE_PACKAGE "" CACHE FILEPATH "Original VB-Audio Pack46 ZIP to include for optional offline installation")
  if(FRAMEDOUBLER_VB_CABLE_PACKAGE)
    file(SHA256 "${FRAMEDOUBLER_VB_CABLE_PACKAGE}" framedoubler_vb_cable_sha256)
    if(NOT framedoubler_vb_cable_sha256 STREQUAL "bc44e8974191a5a2427d6c979e2dab08dbb09925f3f435dfa2f0ba3e45b6eb90")
      message(FATAL_ERROR "FRAMEDOUBLER_VB_CABLE_PACKAGE must be the original VB-Audio Pack46 ZIP")
    endif()
    set_source_files_properties("${FRAMEDOUBLER_VB_CABLE_PACKAGE}" PROPERTIES QT_RESOURCE_ALIAS "VBCABLE_Driver_Pack46.zip")
    qt_add_resources(framedoubler_qml_ui "framedoubler_optional_vb_cable" PREFIX "/optional-drivers"
      FILES "${FRAMEDOUBLER_VB_CABLE_PACKAGE}" OPTIONS -no-compress)
  endif()
  target_compile_features(framedoubler_qml_ui PRIVATE cxx_std_20)
  # Every thread without an explicit size (UI, engine, export worker) reserves the
  # image default. The 32-node EffectChain is 45 KB and the bridge, preset and
  # engine frames hold several (2026-10-18: bridge constructor 400 KB,
  # EngineController::run 385 KB), so 1 MB no longer leaves a safe margin.
  # Reserve only: pages are committed as they are touched.
  target_link_options(framedoubler_qml_ui PRIVATE /STACK:8388608)
  # Qt6::CorePrivate only for QUnifiedTimer's slow mode behind --slow-animations.
  target_link_libraries(framedoubler_qml_ui PRIVATE framedoubler_qml_bridge framedoubler_engine Qt6::CorePrivate dbghelp ole32 rstrtmgr)

  add_executable(framedoubler_qml_data_tests tests/unit/QmlDataDirectoryTests.cpp src/ui/QmlDataDirectory.cpp)
  add_executable(framedoubler_capture_capability_tests tests/unit/CaptureCapabilityTests.cpp)
  add_executable(framedoubler_dshow_format_discovery_tests tests/unit/DirectShowFormatDiscoveryTests.cpp)
  target_compile_features(framedoubler_dshow_format_discovery_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_dshow_format_discovery_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(framedoubler_dshow_format_discovery_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_dshow_format_discovery_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_dshow_format_discovery_tests PRIVATE ole32 oleaut32 strmiids uuid)
  target_compile_features(framedoubler_capture_capability_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_capture_capability_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_capture_capability_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_features(framedoubler_qml_data_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_qml_data_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  # The per-build QML disk cache folder (QmlDiskCache.h).
  add_executable(framedoubler_qml_cache_tests tests/unit/QmlDiskCacheTests.cpp src/ui/QmlDiskCache.cpp)
  target_compile_features(framedoubler_qml_cache_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_qml_cache_tests PRIVATE /utf-8)
  target_include_directories(framedoubler_qml_cache_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_qml_cache_tests PRIVATE Qt6::Core)

  # G0.6: Theme easing curves read back through QML against the design's CSS curves.
  # Loads qml/ from the source tree; runs offscreen with the Qt bin directory on PATH.
  add_executable(framedoubler_qml_easing_tests tests/qml/QmlEasingTests.cpp)
  target_compile_features(framedoubler_qml_easing_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_qml_easing_tests PRIVATE FRAMEDOUBLER_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
  target_link_libraries(framedoubler_qml_easing_tests PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick)

  # G1.6: component smoke tests (Qt Quick Test), tests/qml/quick/tst_*.qml.
  find_package(Qt6 COMPONENTS QuickTest)
  if(TARGET Qt6::QuickTest)
    add_executable(framedoubler_qml_quick_tests tests/qml/QuickSmokeTests.cpp)
    set_target_properties(framedoubler_qml_quick_tests PROPERTIES AUTOMOC ON)
    target_compile_features(framedoubler_qml_quick_tests PRIVATE cxx_std_20)
    target_compile_definitions(framedoubler_qml_quick_tests PRIVATE
      FRAMEDOUBLER_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
      QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/qml/quick")
    target_link_libraries(framedoubler_qml_quick_tests PRIVATE Qt6::Qml Qt6::Quick Qt6::QuickTest)
  endif()
endif()

add_executable(framedoubler_sr_reconstruction_tests tests/integration/SrReconstructionTests.cpp)
  target_compile_features(framedoubler_sr_reconstruction_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_sr_reconstruction_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_sr_reconstruction_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_sr_reconstruction_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_depth_response_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_depth_response_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_definitions(framedoubler_depth_response_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_depth_response_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_bidirectional_flow_tests tests/integration/BidirectionalFlowTests.cpp)
  target_compile_features(framedoubler_bidirectional_flow_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_bidirectional_flow_tests PRIVATE framedoubler_pipeline framedoubler_nvof)
  target_compile_features(framedoubler_motion_validation_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_motion_validation_tests PRIVATE framedoubler_pipeline)
  add_executable(framedoubler_repair_shader_tests tests/integration/RepairShaderTests.cpp)
  add_executable(framedoubler_nr_temporal_gpu_tests tests/integration/NrTemporalGpuTests.cpp)
  add_executable(framedoubler_nr_correction_gpu_tests tests/integration/NrCorrectionGpuTests.cpp)
  target_compile_features(framedoubler_nr_correction_gpu_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_correction_gpu_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_correction_gpu_tests PRIVATE framedoubler_pipeline)
  # Stage-4 defect-audit assertions: GPU-free checks on the architecture-spoof
  # scope and the Ampere re-label policy (see docs/NR_FG_OPTIMIZATION_PLAN_2026-09-29.md).
  # Stage-6 anti-flicker tier assertions (GPU-free: enum narrowing, flat/list
  # agreement, validation, chain-node carry).
  add_executable(framedoubler_nr_antiflicker_tests tests/integration/NrAntiFlickerTests.cpp)
  target_compile_features(framedoubler_nr_antiflicker_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_antiflicker_tests PRIVATE framedoubler_engine)
  # Stage-5 output-stabiliser acceptance (anti-flicker, default off).
  add_executable(framedoubler_nr_hold_gpu_tests tests/integration/NrHoldGpuTests.cpp)
  target_compile_features(framedoubler_nr_hold_gpu_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_hold_gpu_tests PRIVATE framedoubler_pipeline)
  # NR inference reuse: frame selection, Auto controller and settings (GPU-free),
  # and the reuse pass on real D3D12 dispatches.
  add_executable(framedoubler_nr_reuse_tests tests/unit/NrReuseTests.cpp)
  target_compile_features(framedoubler_nr_reuse_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_reuse_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_reuse_gpu_tests tests/integration/NrReuseGpuTests.cpp)
  target_compile_features(framedoubler_nr_reuse_gpu_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_reuse_gpu_tests PRIVATE framedoubler_pipeline)
  add_executable(framedoubler_nr_runtime_assertion_tests tests/integration/NrRuntimeAssertionTests.cpp)
  target_compile_features(framedoubler_nr_runtime_assertion_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_runtime_assertion_tests PRIVATE framedoubler_pipeline)
  add_executable(framedoubler_nr_video_quality_probe tests/integration/NrVideoQualityProbe.cpp)
  target_compile_features(framedoubler_nr_video_quality_probe PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_video_quality_probe PRIVATE framedoubler_engine)
  # NR inference reuse against full inference on a real video (offline readbacks).
  add_executable(framedoubler_nr_reuse_quality_probe tests/integration/NrReuseQualityProbe.cpp)
  target_compile_features(framedoubler_nr_reuse_quality_probe PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_reuse_quality_probe PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_dynamic_size_experiment tests/perf/NrDynamicSizeExperiment.cpp)
  target_compile_features(framedoubler_nr_dynamic_size_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_dynamic_size_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_dynamic_size_experiment PRIVATE framedoubler_ngx)

  add_executable(framedoubler_nr_model_preset_experiment tests/perf/NrModelPresetExperiment.cpp)
  target_compile_features(framedoubler_nr_model_preset_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_model_preset_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_model_preset_experiment PRIVATE framedoubler_ngx)
  add_executable(framedoubler_nr_concurrent_create_experiment tests/perf/NrConcurrentCreateExperiment.cpp)
  target_compile_features(framedoubler_nr_concurrent_create_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_concurrent_create_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_concurrent_create_experiment PRIVATE framedoubler_ngx)
  add_executable(framedoubler_nr_rebuild_benchmark tests/perf/NrRebuildBenchmark.cpp)
  target_compile_features(framedoubler_nr_rebuild_benchmark PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_rebuild_benchmark PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_rebuild_benchmark PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_static_input_experiment tests/perf/NrStaticInputExperiment.cpp)
  target_compile_features(framedoubler_nr_static_input_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_static_input_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_static_input_experiment PRIVATE framedoubler_engine bcrypt)
  add_executable(framedoubler_nr_paused_residual_experiment tests/perf/NrPausedResidualExperiment.cpp)
  target_compile_features(framedoubler_nr_paused_residual_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_paused_residual_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_paused_residual_experiment PRIVATE framedoubler_engine bcrypt)
  add_executable(framedoubler_paused_present_experiment tests/perf/PausedPresentExperiment.cpp)
  target_compile_features(framedoubler_paused_present_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_paused_present_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_paused_present_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_gpu_competition_load tests/perf/NrGpuCompetitionLoad.cpp)
  target_compile_features(framedoubler_nr_gpu_competition_load PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_gpu_competition_load PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_gpu_competition_load PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_recent_cache_experiment tests/perf/NrRecentCacheExperiment.cpp)
  add_executable(framedoubler_nr_prewarm_experiment tests/perf/NrPrewarmExperiment.cpp)
  target_compile_features(framedoubler_nr_prewarm_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_prewarm_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_prewarm_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_ngx_compute_queue_experiment tests/perf/NgxComputeQueueExperiment.cpp)
  target_compile_features(framedoubler_ngx_compute_queue_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_ngx_compute_queue_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_ngx_compute_queue_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_graph_queue_experiment tests/perf/NrGraphQueueExperiment.cpp)
  target_compile_features(framedoubler_nr_graph_queue_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_graph_queue_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_graph_queue_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_mixed_resolution_experiment tests/perf/NrMixedResolutionExperiment.cpp)
  target_compile_features(framedoubler_nr_mixed_resolution_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_mixed_resolution_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_mixed_resolution_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_auto_controller_tests tests/perf/AutoNrControllerTests.cpp)
  target_compile_features(framedoubler_nr_auto_controller_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_nr_auto_controller_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_nr_auto_pool_experiment tests/perf/NrAutoPoolExperiment.cpp)
  target_compile_features(framedoubler_nr_auto_pool_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_auto_pool_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_auto_pool_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_letterbox_experiment tests/perf/NrLetterboxExperiment.cpp)
  target_compile_features(framedoubler_nr_letterbox_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_letterbox_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_letterbox_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_queue_migration_experiment tests/perf/NrQueueMigrationExperiment.cpp)
  target_compile_features(framedoubler_nr_queue_migration_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_queue_migration_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_queue_migration_experiment PRIVATE framedoubler_engine)
  add_executable(framedoubler_nr_export_pipeline_experiment tests/perf/NrExportPipelineExperiment.cpp)
  target_compile_features(framedoubler_nr_export_pipeline_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_export_pipeline_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_export_pipeline_experiment PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_nr_recent_cache_experiment PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_recent_cache_experiment PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_recent_cache_experiment PRIVATE framedoubler_engine bcrypt)
  add_executable(framedoubler_nr_core_cache_contract_tests tests/perf/NrCoreCacheContractTests.cpp)
  target_compile_features(framedoubler_nr_core_cache_contract_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_core_cache_contract_tests PRIVATE /utf-8)
  target_link_libraries(framedoubler_nr_core_cache_contract_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_nr_temporal_gpu_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_nr_temporal_gpu_tests PRIVATE framedoubler_pipeline)
  add_executable(framedoubler_gpu_timing_tests tests/integration/GpuTimingTests.cpp)
  target_compile_features(framedoubler_gpu_timing_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_gpu_timing_tests PRIVATE framedoubler_pipeline)
  target_compile_features(framedoubler_repair_shader_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_repair_shader_tests PRIVATE framedoubler_pipeline)
  target_include_directories(framedoubler_repair_fg_tests PRIVATE ${FFMPEG_INCLUDE_DIRS})
  target_compile_features(framedoubler_repair_fg_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_repair_fg_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(framedoubler_repair_fg_tests PRIVATE framedoubler_pipeline framedoubler_sinks framedoubler_nvof)

  # Headless quality-core runner (Playbook R3.3): the phase5 gate's quality
  # FrameDoubler (todo P3-2): PushFPS automatic HUD detection, pure CPU code and its tests.
  add_executable(framedoubler_fd_hud_still_tests tests/unit/FdHudStillTests.cpp)
  target_compile_features(framedoubler_fd_hud_still_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_hud_still_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_overlay_tests tests/unit/FdOverlayTests.cpp)
  target_compile_features(framedoubler_fd_overlay_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_overlay_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_benchmark_tests tests/unit/FdBenchmarkTests.cpp)
  target_compile_features(framedoubler_fd_benchmark_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_benchmark_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_quality_tests tests/unit/FdQualityTests.cpp src/engine/FdQuality.cpp)
  target_compile_features(framedoubler_fd_quality_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_quality_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_clip_markers_tests tests/unit/FdClipMarkersTests.cpp)
  target_compile_features(framedoubler_fd_clip_markers_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_clip_markers_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_diagnostic_redaction_tests tests/unit/DiagnosticRedactionTests.cpp)
  target_compile_features(framedoubler_diagnostic_redaction_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_diagnostic_redaction_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_options(framedoubler_diagnostic_redaction_tests PRIVATE /utf-8)
  add_executable(framedoubler_fd_compare_plan_tests tests/unit/FdComparePlanTests.cpp src/engine/RecordingComparePlan.cpp)
  target_compile_features(framedoubler_fd_compare_plan_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_compare_plan_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  # FrameDoubler (from PushFPS, todo P3-5): a sharper capture format at another frame rate (pure).
  add_executable(framedoubler_fd_capture_sharper_tests tests/unit/FdCaptureSharperTests.cpp)
  target_compile_features(framedoubler_fd_capture_sharper_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_capture_sharper_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_compile_options(framedoubler_fd_capture_sharper_tests PRIVATE /utf-8)   # CaptureFormatSelection.h has Chinese labels
  add_executable(framedoubler_sound_profile_tests tests/unit/SoundProfileTests.cpp src/sink/SoundProfile.cpp)
  target_compile_features(framedoubler_sound_profile_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_sound_profile_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_audio_mix_tests tests/unit/FdAudioMixTests.cpp src/engine/FdAudioMix.cpp)
  target_compile_features(framedoubler_fd_audio_mix_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_audio_mix_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_fd_hud_tests tests/unit/FdHudTests.cpp tests/unit/FdHudPictureTests.cpp src/engine/FdHud.cpp)
  target_compile_features(framedoubler_fd_hud_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_fd_hud_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_library(framedoubler_engine STATIC src/engine/EngineController.cpp src/engine/EngineWatchdog.cpp src/engine/CaptureDriverWorker.cpp src/engine/PreviewGpuSession.cpp src/engine/CaptureGraphPreparation.cpp src/engine/EngineControllerImage.cpp src/engine/PosterFrame.cpp src/engine/EffectChain.cpp src/engine/PresetLibrary.cpp src/ui/PlayerUiFacade.cpp src/engine/TiledImageProcessor.cpp src/engine/PresetStore.cpp src/engine/VideoPresenter.cpp src/engine/DisplayStateService.cpp src/engine/VideoExportJob.cpp src/engine/ExportStreams.cpp src/engine/ExportQueue.cpp src/engine/ExportJobManager.cpp src/engine/FgCompatibilityProbe.cpp src/engine/LiveRecorder.cpp src/engine/LiveScreenshot.cpp src/engine/ClipTrim.cpp src/engine/ReplayBuffer.cpp src/engine/MicrophoneCapture.cpp
    src/engine/FdHud.cpp src/engine/FdHudSampler.cpp src/engine/FdQuality.cpp src/engine/FdQualityProbe.cpp
    src/engine/RecordingCompare.cpp src/engine/RecordingComparePlan.cpp src/pipeline/FdAmbientPass.cpp src/engine/FdAudioMix.cpp)
  add_dependencies(framedoubler_engine framedoubler_shader_fd_canvas_convert framedoubler_shader_fd_compare_raw
    framedoubler_shader_fd_compare_vertical framedoubler_shader_fd_compare_sbs framedoubler_shader_fd_compare_overlay
    framedoubler_shader_fd_ambient_down framedoubler_shader_fd_ambient_blur)
  target_sources(framedoubler_pipeline PRIVATE
    src/guidance/GpuDisOpticalFlow.cpp third_party/gpu-dis/src/gpu/native_strict_dis_provider.cpp)
  target_include_directories(framedoubler_pipeline PRIVATE third_party/gpu-dis/src/gpu)
  include(cmake/FrameDoublerGpuDis.cmake)
  framedoubler_add_compute_shader(framedoubler_shader_gpu_dis_luma GpuDisLuma)
  framedoubler_add_compute_shader(framedoubler_shader_gpu_dis_validate GpuDisValidate)
  add_dependencies(framedoubler_pipeline framedoubler_shader_gpu_dis framedoubler_shader_gpu_dis_luma framedoubler_shader_gpu_dis_validate)
  target_compile_features(framedoubler_engine PUBLIC cxx_std_20)
  target_link_libraries(framedoubler_engine PUBLIC advapi32 PRIVATE windowsapp)
  target_compile_options(framedoubler_engine PRIVATE /utf-8)
  target_compile_definitions(framedoubler_engine PUBLIC FRAMEDOUBLER_PROJECT_ROOT="${CMAKE_CURRENT_SOURCE_DIR}" FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_link_libraries(framedoubler_engine PUBLIC framedoubler_pipeline framedoubler_sources framedoubler_sinks framedoubler_ngx framedoubler_nvof)
  add_executable(framedoubler_vfg_export_probe tests/integration/VfgExportProbe.cpp)
  target_compile_features(framedoubler_vfg_export_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_vfg_export_probe PRIVATE /utf-8)
  target_link_libraries(framedoubler_vfg_export_probe PRIVATE framedoubler_engine)
  add_executable(framedoubler_video_ai_export_probe tests/integration/VideoAiExportProbe.cpp)
  target_compile_features(framedoubler_video_ai_export_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_video_ai_export_probe PRIVATE /utf-8)
  target_link_libraries(framedoubler_video_ai_export_probe PRIVATE framedoubler_engine)
  add_executable(framedoubler_preset_library_tests tests/unit/PresetLibraryTests.cpp src/engine/PresetLibrary.cpp src/engine/EffectChain.cpp)
target_link_options(framedoubler_preset_library_tests PRIVATE /STACK:33554432) # Preset apply recurses over 21 KB ChainConfiguration frames; the default 1 MB stack is too close to the edge.
add_executable(framedoubler_hdr_tuning_tests tests/unit/HdrOutputTuningTests.cpp src/engine/PresetLibrary.cpp src/engine/EffectChain.cpp)
target_compile_features(framedoubler_hdr_tuning_tests PRIVATE cxx_std_20)
target_include_directories(framedoubler_hdr_tuning_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# framedoubler_base carries /utf-8 and NOMINMAX (PresetLibrary.cpp has Chinese literals and uses std::max).
target_link_libraries(framedoubler_hdr_tuning_tests PRIVATE framedoubler_base)
target_link_options(framedoubler_hdr_tuning_tests PRIVATE /STACK:33554432)
  target_compile_features(framedoubler_preset_library_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_preset_library_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_preset_library_tests PRIVATE framedoubler_base)
  add_executable(framedoubler_anr_settings_tests tests/unit/AnrSettingsTests.cpp src/engine/PresetLibrary.cpp src/engine/PresetStore.cpp src/engine/EffectChain.cpp)
  target_compile_features(framedoubler_anr_settings_tests PRIVATE cxx_std_20)
  target_link_libraries(framedoubler_anr_settings_tests PRIVATE framedoubler_base)
  target_compile_options(framedoubler_anr_settings_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_anr_settings_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  add_executable(framedoubler_vfg_settings_tests tests/unit/VfgSettingsTests.cpp src/engine/PresetLibrary.cpp src/engine/PresetStore.cpp src/engine/EffectChain.cpp)
  target_compile_features(framedoubler_vfg_settings_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_vfg_settings_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_vfg_settings_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_vfg_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_vfg_settings_tests PRIVATE framedoubler_base)
  add_executable(framedoubler_video_ai_settings_tests tests/unit/VideoAiSettingsTests.cpp src/engine/PresetLibrary.cpp src/engine/PresetStore.cpp src/engine/EffectChain.cpp)
  target_compile_features(framedoubler_video_ai_settings_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_video_ai_settings_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_video_ai_settings_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_video_ai_settings_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_video_ai_settings_tests PRIVATE framedoubler_base)
  target_link_options(framedoubler_video_ai_settings_tests PRIVATE /STACK:33554432)
  add_executable(framedoubler_effect_availability_tests tests/unit/EffectAvailabilityTests.cpp)
  target_compile_features(framedoubler_effect_availability_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_effect_availability_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

  add_executable(framedoubler_effect_chain_tests tests/unit/EffectChainTests.cpp src/engine/EffectChain.cpp)
  target_compile_features(framedoubler_effect_chain_tests PRIVATE cxx_std_20)
  target_include_directories(framedoubler_effect_chain_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_effect_chain_tests PRIVATE framedoubler_base)
  # Large independent settings/descriptor fixtures, like the preset contracts.
  target_link_options(framedoubler_effect_chain_tests PRIVATE /STACK:33554432)
  add_executable(framedoubler_nr_export_size_tests tests/integration/NrExportSizeTests.cpp)
  target_compile_features(framedoubler_nr_export_size_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_nr_export_size_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_nr_export_size_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_options(framedoubler_nr_export_size_tests PRIVATE /STACK:33554432)
  target_link_libraries(framedoubler_nr_export_size_tests PRIVATE framedoubler_engine)

  add_executable(framedoubler_repair_preset_tests tests/unit/RepairPresetTests.cpp src/engine/PresetStore.cpp)
  # CPU bake of the colour grade: no GPU, no engine link - the tables the ingest
  # shader reads are pure maths and must be verifiable without a device.
  add_executable(framedoubler_color_grade_tests tests/unit/ColorGradeTableTests.cpp)
  target_compile_features(framedoubler_color_grade_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_color_grade_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_color_grade_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_color_grade_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_color_grade_tests PRIVATE framedoubler_pipeline)
  # GPU contract for the v4 colour chain: identity when off/neutral, exposure,
  # curve, saturation and hue, all through a real graph and its ingest pass.
  add_executable(framedoubler_color_grade_gpu_tests tests/integration/ColorGradeGpuTests.cpp src/engine/EffectChain.cpp)
  target_compile_features(framedoubler_color_grade_gpu_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_color_grade_gpu_tests PRIVATE /utf-8 /WX-)
  target_compile_definitions(framedoubler_color_grade_gpu_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_color_grade_gpu_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(framedoubler_color_grade_gpu_tests PRIVATE framedoubler_pipeline framedoubler_sinks)
  # Byte-exact regression for the effect insertion slots (colour today, more
  # effects later): one frame per configuration through the real graph, printed
  # as SHA-256 so a build from before a change can be compared with one after it.
  add_executable(framedoubler_effect_slot_regression_tests tests/integration/EffectSlotRegressionTests.cpp)
  # GPU quality / HDR / temporal / slot / tiled / timing checks of the anti-aliasing effect (#53).
  add_executable(framedoubler_anti_alias_gpu_tests tests/integration/AntiAliasGpuTests.cpp)
  target_compile_features(framedoubler_anti_alias_gpu_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_anti_alias_gpu_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_anti_alias_gpu_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_anti_alias_gpu_tests PRIVATE framedoubler_engine)
  # Beauty node: face detector, passes and their tests.
  include(cmake/FrameDoublerBeauty.cmake)
  target_compile_features(framedoubler_effect_slot_regression_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_effect_slot_regression_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_effect_slot_regression_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_effect_slot_regression_tests PRIVATE framedoubler_engine)
  # Adobe .cube parsing + the runtime LUT store (CPU only).
  add_executable(framedoubler_color_lut_tests tests/unit/ColorLutTests.cpp src/engine/ColorLut.cpp)
  target_compile_features(framedoubler_color_lut_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_color_lut_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_color_lut_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_color_lut_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_color_lut_tests PRIVATE framedoubler_base bcrypt)
  # Named colour looks + .vpcolor export/import (CPU only).
  add_executable(framedoubler_color_look_tests tests/unit/ColorLookTests.cpp src/engine/ColorLookStore.cpp)
  target_compile_features(framedoubler_color_look_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_color_look_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_color_look_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_color_look_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_color_look_tests PRIVATE framedoubler_base)
  target_compile_features(framedoubler_repair_preset_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_repair_preset_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_repair_preset_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_repair_preset_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_replay_buffer_tests tests/unit/ReplayBufferTests.cpp src/engine/ReplayBuffer.cpp src/sink/RecordingAudioTap.cpp)
  target_compile_features(framedoubler_replay_buffer_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_replay_buffer_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_replay_buffer_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_replay_buffer_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_executable(framedoubler_ui_contract_tests tests/unit/UiContractTests.cpp src/engine/PresetStore.cpp)
  target_compile_features(framedoubler_ui_contract_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_ui_contract_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_ui_contract_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_include_directories(framedoubler_ui_contract_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  add_dependencies(framedoubler_engine framedoubler_shader_hdr_video_sr framedoubler_shader_present_blit framedoubler_shader_hdr_coverage framedoubler_shader_fullscreen_frame_stats)
  add_executable(framedoubler_hdr_color_tests tests/integration/HdrColorTests.cpp)
  add_executable(framedoubler_hdr_output_tuning_gpu_tests tests/integration/HdrOutputTuningGpuTests.cpp)
  target_compile_features(framedoubler_hdr_output_tuning_gpu_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_hdr_output_tuning_gpu_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_hdr_output_tuning_gpu_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_cpu_yuv_upload_tests tests/integration/CpuYuvUploadTests.cpp)
  target_compile_features(framedoubler_cpu_yuv_upload_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_cpu_yuv_upload_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_cpu_yuv_upload_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_multichannel_tests tests/integration/MultichannelTests.cpp)
  target_compile_features(framedoubler_multichannel_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_multichannel_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_multichannel_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_hdr_enhancement_tests tests/integration/HdrEnhancementTests.cpp)
  add_executable(framedoubler_video_hdr_tests tests/integration/VideoHdrTests.cpp)
  target_compile_features(framedoubler_video_hdr_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_video_hdr_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_video_hdr_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_hdr_enhancement_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_hdr_enhancement_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_hdr_enhancement_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_source_fidelity_tests tests/integration/SourceFidelityTests.cpp)
  add_executable(framedoubler_file_safety_tests tests/integration/FileSafetyTests.cpp)
  target_compile_features(framedoubler_file_safety_tests PRIVATE cxx_std_20)
  target_compile_options(framedoubler_file_safety_tests PRIVATE /utf-8)
  target_compile_definitions(framedoubler_file_safety_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_file_safety_tests PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_source_fidelity_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_source_fidelity_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_source_fidelity_tests PRIVATE framedoubler_engine)
  add_executable(framedoubler_hw_import_image_tests tests/integration/HardwareImportImageTests.cpp)
  target_compile_features(framedoubler_hw_import_image_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_hw_import_image_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_hw_import_image_tests PRIVATE framedoubler_engine)
  # Headless export harness: verifies the frame-timestamp policy (tail snap,
  # dropped-sample gap fill, hard refusal) without the GUI.
  add_executable(framedoubler_export_probe tools/export_probe/main.cpp)
  target_compile_features(framedoubler_export_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_export_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_export_probe PRIVATE framedoubler_engine)
  target_compile_features(framedoubler_hdr_color_tests PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_hdr_color_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_link_libraries(framedoubler_hdr_color_tests PRIVATE framedoubler_engine)

  # matrix executes through the shared product libraries only.
  add_executable(framedoubler_quality_probe
    tools/quality_probe/main.cpp
    tools/nr_harness/harness_util.cpp
  )
  framedoubler_apply_warnings(framedoubler_quality_probe)
  target_compile_options(framedoubler_quality_probe PRIVATE /WX-)
  target_compile_features(framedoubler_quality_probe PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_quality_probe PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
  target_include_directories(framedoubler_quality_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_quality_probe PRIVATE
    framedoubler_pipeline framedoubler_sources framedoubler_media framedoubler_ngx framedoubler_nvof framedoubler_sinks
    ${FFMPEG_LIBRARIES} psapi dxgi shell32)
  add_dependencies(framedoubler_quality_probe
    framedoubler_shader_yuv_to_rgb framedoubler_shader_parity_encode
    framedoubler_shader_parity_decode framedoubler_shader_scale_blit
    framedoubler_shader_nv12_upload framedoubler_shader_nvof_densify)

  # UI migration guard: per-frame output hashes for fixed stage configurations.
  add_executable(framedoubler_chain_hash_probe tools/chain_hash_probe/main.cpp)
  target_compile_features(framedoubler_chain_hash_probe PRIVATE cxx_std_20)
  target_compile_options(framedoubler_chain_hash_probe PRIVATE /WX-)
  target_compile_definitions(framedoubler_chain_hash_probe PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_chain_hash_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(framedoubler_chain_hash_probe PRIVATE
    framedoubler_pipeline framedoubler_sources framedoubler_media framedoubler_ngx framedoubler_nvof framedoubler_sinks
    ${FFMPEG_LIBRARIES} dxgi shell32)
  add_dependencies(framedoubler_chain_hash_probe framedoubler_quality_probe)

  # Phase 6 realtime engine probe: decode -> SR -> NR -> NVOF -> DLSSG -> present.
  if(FRAMEDOUBLER_ENABLE_EXPERIMENTAL_DLSSNR AND EXISTS "${FRAMEDOUBLER_NVOF_SDK_ROOT}/NvOFInterface/nvOpticalFlowCommon.h")
    add_executable(framedoubler_player_probe
      tools/player_probe/main.cpp
      tools/nr_harness/harness_util.cpp
    )
    framedoubler_apply_warnings(framedoubler_player_probe)
    target_compile_options(framedoubler_player_probe PRIVATE /WX-)
    target_compile_features(framedoubler_player_probe PRIVATE cxx_std_20)
    target_compile_definitions(framedoubler_player_probe PRIVATE
      UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
      FRAMEDOUBLER_SHADER_DIR="${CMAKE_BINARY_DIR}/shaders")
    target_link_libraries(framedoubler_player_probe PRIVATE
      framedoubler_media framedoubler_gfx framedoubler_ngx framedoubler_nvof framedoubler_parity framedoubler_sinks framedoubler_pipeline
      ${FFMPEG_LIBRARIES} psapi ole32 mmdevapi avrt)
    add_dependencies(framedoubler_player_probe
      framedoubler_shader_yuv_to_rgb framedoubler_shader_parity_encode
      framedoubler_shader_parity_decode framedoubler_shader_scale_blit framedoubler_shader_nv12_upload
      framedoubler_shader_present_blit framedoubler_shader_nvof_densify)
  endif()
endif()

# Clip generator: links the openh264-enabled toolchain FFmpeg ONLY.
if(FRAMEDOUBLER_CLIP_TOOLS_ROOT AND EXISTS "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/include/libavcodec/avcodec.h")
  add_executable(framedoubler_clip_gen tools/clip_generator/main.cpp)
  framedoubler_apply_warnings(framedoubler_clip_gen)
  target_compile_options(framedoubler_clip_gen PRIVATE /WX-)
  target_compile_features(framedoubler_clip_gen PRIVATE cxx_std_20)
  target_compile_definitions(framedoubler_clip_gen PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_include_directories(framedoubler_clip_gen PRIVATE "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/include")
  target_link_directories(framedoubler_clip_gen PRIVATE "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/lib")
  target_link_libraries(framedoubler_clip_gen PRIVATE
    framedoubler_base
    "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/lib/avcodec.lib"
    "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/lib/avformat.lib"
    "${FRAMEDOUBLER_CLIP_TOOLS_ROOT}/lib/avutil.lib")
endif()

# Layered protection overlays require a modern Windows compatibility manifest.
if(TARGET framedoubler_qml_ui)
  set(FRAMEDOUBLER_RESOURCE_FILENAME "FrameDoubler.exe")  # FrameDoubler: the packaged name (app\FrameDoubler.exe)
  configure_file(apps/framedoubler/version.rc.in ${CMAKE_CURRENT_BINARY_DIR}/framedoubler-qml-version.rc @ONLY)
  target_sources(framedoubler_qml_ui PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/framedoubler-qml-version.rc)
endif()
configure_file(apps/framedoubler/resource.h ${CMAKE_CURRENT_BINARY_DIR}/framedoubler-resource.h COPYONLY)
configure_file(assets/icons/app-icon.ico ${CMAKE_CURRENT_BINARY_DIR}/framedoubler.ico COPYONLY)  # FrameDoubler icon, FrameDoubler resource name
if(TARGET framedoubler_qml_ui)
  # Depend on the copies the resource compiler actually reads: the source icon kept an older time than
  # the compiled resource, so the FrameDoubler icon stayed in the program after the icon changed.
  set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/framedoubler-qml-version.rc PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/framedoubler.ico;${CMAKE_CURRENT_BINARY_DIR}/framedoubler-resource.h")
endif()
if(TARGET framedoubler_qml_ui)
  # Copied next to the link step and named relatively: a short link line keeps
  # link.exe off the (ANSI-decoded) response file.
  configure_file(apps/framedoubler/framedoubler.manifest ${CMAKE_CURRENT_BINARY_DIR}/framedoubler-qml.manifest COPYONLY)
  target_link_options(framedoubler_qml_ui PRIVATE "/MANIFESTINPUT:framedoubler-qml.manifest")
endif()
