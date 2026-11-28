# Capture device source provenance

## DirectShow capture and AVerMedia HDR

The WDM upstream crossbar helpers in `include/veyra/source/DirectShowCaptureSetup.h`
are adapted from OBS `libdshowcapture` at the same fixed commit
`c13d4b7b0c66979396ba0a9060c9aafc15bb7b22`: `source/device.cpp`
(`FindCrossbar`, `ConnectPins`) and `source/dshow-base.cpp` (`GetPinMedium`,
`GetFilterByMedium`, `DirectConnectFilters`). Copyright (C) 2023 Lain Bailey,
LGPL-2.1-or-later; see `licenses/capture/LIBDSHOWCAPTURE_LGPL.txt`.
Veyra adds medium bounds and direction validation, multiple-medium matching,
existing-connection protection and HRESULT reporting. It connects the upstream
graph edge without changing the user's physical input routing. HDYC recognition
also follows the format contract in that commit's `source/dshow-formats.cpp`;
Veyra reuses its existing UYVY GPU ingress and retains explicit color metadata.
These adaptations do not constitute Blackmagic hardware certification.

The Blackmagic-specific allocator negotiation and terminal renderer flag in
`src/source/NativeCaptureSink.cpp`, and output-selected direct connection in
`src/source/CaptureCardSource.cpp`, additionally adapt `CapturePin::GetAllocator`,
`GetAllocatorRequirements`, `MiscFlagsHandler::GetMiscFlags` and
`HDevice::ConnectPins` from that same commit (`source/capture-filter.cpp`,
`source/device.cpp`, Copyright (C) 2023 Lain Bailey, LGPL-2.1-or-later).
Veyra limits this compatibility policy to Blackmagic/DeckLink video, retains
the upstream-selected allocator for diagnostics, and preserves its own
blocking, stop/flush, sample-size and negotiated media-contract checks.

The AVerMedia hardware HDR-to-SDR property request in
`src/source/CaptureCardSource.cpp` is adapted from `source/device-vendor.cpp`
(`SetTonemapperAvermedia`) in [obsproject/libdshowcapture](https://github.com/obsproject/libdshowcapture/tree/c13d4b7b0c66979396ba0a9060c9aafc15bb7b22),
fixed commit `c13d4b7b0c66979396ba0a9060c9aafc15bb7b22`, Copyright (C) 2023
Lain Bailey, LGPL-2.1-or-later (see `licenses/capture/LIBDSHOWCAPTURE_LGPL.txt`). Veyra restricts
the protocol to the selected AVerMedia filter, logs Set/Get results, and applies
the wide/narrow format policy at each connection before SetFormat. Unsupported
properties remain an explicit warning. This does not prove the GC573 15 FPS
cause or provide unsupported Elgato 4K X HID control.

## Elgato HDR control

MIT adaptations in `src/source/ElgatoHdrControl.cpp` and its header:

- https://github.com/elgatosf/capture-device-support at
  `fe9630974d47f51bf54826e72fb8b654e620aa93`, `SampleCode/DriverInterface.cpp`
  and `Library/HDMIInfoFramesAPI.h`: private property GUID, IDs 720/721/722,
  two-part HDR packet and hardware HDR-to-SDR control protocol. Copyright
  (c) 2022 Corsair Memory, Inc.
- https://github.com/nitlink-dev/nitlink at
  `4f8a723406f63c6e92832488a6022fcf25233871`,
  `src/capture/elgato_hdr_control.cpp` and `elgato_device_identity.h`:
  exact MK.2 aliases, packet read size checks and hardware/native HDR pairing;
  `IsElgatoDevice` identity rule; `src/renderer/dx11_renderer.cpp`
  `yuv2020ToRgb_Limited`: limited-range luma with full-range chroma for HDR
  P010 from Elgato cards other than the MK.2 (MK.2 keeps 64..960 chroma).
  Copyright (c) 2026 NitLink Contributors.

Veyra changes: use the already selected DirectShow filter instead of opening
another device; validate packet length/type/checksum; retain manual overrides;
log HRESULT/readback and restore a readable initial tonemap value on close.
2026-10-11: the vendor tonemap control covers every Elgato filter name (strict
only for MK.2 P010; other models may lack the property set); 8-bit formats
request the card's hardware tonemapper as OBS libdshowcapture
(`SetVendorTonemapperUsage`, behaviour only, no code copied) does; the
non-MK.2 P010 chroma rule is a per-source flag (`fullRangeChroma`) honoured by
`YuvToLinearRgb.hlsl`, applied only when the user leaves range on auto. No
vendor shader, SDK header or binary is vendored.
2026-11-16: `readElgato4kxHdrPacket` adapts the Elgato 4K X source-HDR query
from Nitlink at `f39b909517f95791d97e64463fc65e5be7a17fcc`,
`src/capture/elgato_hdr_control.cpp` (`ReadXuBlocks`) and
`elgato_4kx_source.h`: UVC extension unit GUID, selector 2/1 length and
request/reply mailbox, readiness and HDR InfoFrame requests (Nitlink credits
13bm/elgato4k-linux for the protocol; no code from that project is used).
Veyra changes: uses the selected filter, sends one query per connection
instead of polling, stops after a rejected first write, checks the reply
framing and checksum, and validates the InfoFrame with the existing parser. Full license:
`licenses/capture/ELGATO_NITLINK_MIT.txt`.

## AVerMedia vendor audio graph

Follow-up: [PR64](https://github.com/Likely7/Veyra-NRVideo/pull/64), fixed commit `a7034d67ab75e16f85a17e123b9b07d391a7c75c`, contributes conditional non-PCM arming, sign-extended format classification, framed decode and nonfatal PCM delivery rejection. Veyra adapts unknown/failed optional SDK queries, verified readback, bounded rejection recovery and complete multi-frame payload tests. ABI reference additionally includes `avt_device_opener/include/AVerMediaVendorSdkLoader.h` at the same fixed AVerMedia public commit below; no vendor implementation or binary is copied. SDK/DeviceOpener test fixtures are independently authored source-only doubles.

- Integration source: [Se7eNHea7eN/Veyra-NRVideo PR63](https://github.com/Likely7/Veyra-NRVideo/pull/63), fixed commit `4db24dada13748364d7e613bc4160224b330a7d2`, Veyra GPL-3.0 repository. The original graph adapter is credited to that contribution.
- Adapted files: `include/veyra/source/AverMediaVendorAudio.h`, `src/source/AverMediaVendorAudio.cpp`, `src/source/CaptureCardSource.cpp`, and CMake. Veyra additions split bounded carrier handling into `AverMediaAudioCarrier`, add strict identity/public-ABI declarations in `AverMediaVendorProtocol`, format-aware decoding in `BitstreamAudio`, and source-only test doubles/codec tests.
- ABI reference only: AVerMedia's [obs-MultichannelAudio public headers](https://github.com/AVerMedia-Technologies-Inc/obs-MultichannelAudio/tree/7d1250b42e42f964b4fa3a6bcb7269cc09a1e798/avt_dshow_core/include), fixed commit `7d1250b42e42f964b4fa3a6bcb7269cc09a1e798`. Its repository contains a GPL-2.0 license. No OBS implementation source or proprietary vendor implementation is copied into Veyra; local declarations describe the public x64 call contract (`AudioDevice`, `AudioDealer`, `AUDIO_SAMPLE_INFO`, `DeviceInfo`, and `LogHelper`).
- Changes include STA ownership, bounded asynchronous startup/recovery, exact device matching, callback lifetime protection, guarded external calls/log formatting, continuously detected IEC 61937, and actual decoded channel-layout changes. The separately installed `avt_dshow_core.dll` and its dependencies are loaded in place by absolute path; they are never modified or included in source or test fixtures. Users must install the official AVerMedia Multichannel Audio component themselves. This does not grant redistribution rights or certify untested card/driver versions.
