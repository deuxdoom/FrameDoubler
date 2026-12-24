# H.264 slice capacity repair

Base: FFmpeg n9.0.1 with the original vcpkg 9.0.1#1 patches. FFmpeg remains LGPL-2.1-or-later in the recorded configuration; this patch does not enable GPL/nonfree/external codec features.

The H.264 D3D12 backend uses `MAX_SLICES` from `libavcodec/h264dec.h` for its fixed slice-control array. A console 1080p H.264 stream can carry 68 slices per picture, exceeding the original 32. `ps5-h264-slices.patch` increases capacity to 256, a power of two required by the internal ring indexing. This does not re-encode the stream or change bitrate, resolution or GPU decoding.

1. Copy the matching vcpkg-patched source tree to a new external directory; do not mix it with another vcpkg build currently in progress.
2. Apply `git apply /path/to/ps5-h264-slices.patch` from that source directory. Verify `h264dec.h` has `MAX_SLICES 256`.
3. Run `prepare-slice-build.py` with explicit `--reference-bin`, `--source`, `--build`, `--prefix`, `--msys`, `--msvc-bin`, `--nasm` and `--output` paths. Reference-bin is the existing compatible FFmpeg DLL directory. MSYS is its installation root; MSVC-bin is the VS x64 compiler directory; nasm is the assembler directory. The helper queries the existing DLL's LGPL configuration and only changes installation/archive-tool paths.
4. In a VS x64 developer environment run MSYS `bash.exe <output-script>`. The script puts MSVC first in PATH so MSYS `link.exe` cannot replace the MSVC linker. It performs configure, `make -j8`, and `make install` into the separate prefix.
5. Test the rebuilt DLLs before replacing local development dependencies. Preserve the baseline DLLs and record all five rebuilt DLL SHA-256 values, the patched header SHA-256, patch SHA-256 and unchanged configuration in `share/ffmpeg/local-build.json`. This is a provenance record, not a runtime DLL lock.
6. Convert a 1080p H.264 file with more than 32 slices per picture in FrameDoubler and compare the hardware-decoded picture with software decoding of the same file.

For a release using the patched FFmpeg build, include the corresponding patched source and its build record with the license and vcpkg SPDX files.

For the 2026-10-09 compressed-subtitle repair, additionally pass `--zlib-prefix`
to `prepare-slice-build.py`. This changes only `--disable-zlib` to
`--enable-zlib`, using the existing static zlib 1.3.2 built with `/MD` and its
pkg-config metadata. Preserve dav1d's `PKG_CONFIG_PATH` in the child process.
The original MinGW pkg-config corrupts non-ASCII include paths, so use an ASCII
path or a junction alias for the source, build and prefix directories.
Supply `--zlib-source` when packaging the corresponding source, and include
`share/zlib` notices/provenance. The baseline vcpkg FFmpeg SPDX identifies the
base port; the new `local-build.json` identifies the actual rebuilt DLLs.

# D3D12VA reference-only pool repair

`d3d12va-reference-only-pool.patch` is an unchanged backport of upstream FFmpeg commit [`bcd2c69e087a09b07cf45c6bd2428ee1ccb2925c`](https://github.com/FFmpeg/FFmpeg/commit/bcd2c69e087a09b07cf45c6bd2428ee1ccb2925c) "avcodec/d3d12va: fix reference-only resource pool exhaustion" by Kacper Michajłow, 2026-06-22. The n9.0.1/vcpkg 9.0.1#1 preimage of `libavcodec/d3d12va_decode.c` is the same blob as upstream's parent (`4e714efb1a1a`), so the hunks apply verbatim. It touches only that file; license stays LGPL-2.1-or-later and the configure line is unchanged.

Drivers that report `D3D12_VIDEO_DECODE_CONFIGURATION_FLAG_REFERENCE_ONLY_ALLOCATIONS_REQUIRED` (AMD RX 9070 XT: `configFlags=0x4` for H.264 and HEVC Main/Main10) decode references into a separate reference-only pool of `max_num_ref + 1` slots. n9.0.1 gave a recycled output surface a new slot instead of reusing its existing one and only searched `max_num_ref` slots, so the pool ran out and hardware decoding stopped with "No space for new Reference frame!" and `avcodec_send_packet` -22. The patch reuses the slot already mapped to the output resource and iterates the full allocated pool. Decoders without the flag never allocate the map and are unaffected.

Apply it to the same source copy after `ps5-h264-slices.patch` (step 2 above; the two touch different files and apply in either order), then build as described above:

1. `git apply --check /path/to/d3d12va-reference-only-pool.patch`, then `git apply` it.
2. Verify `libavcodec/d3d12va_decode.c` has five `for (... < ctx->max_num_ref + 1; ...)` loops plus `if (i == ctx->max_num_ref + 1)`, and record this patch's SHA-256 in `local-build.json` next to the slice patch's (step 5 above; `prepare-slice-build.py` does not record it automatically).
3. On a REFERENCE_ONLY GPU, hardware-decode a long H.264 file and confirm no "No space for new Reference frame!" and no `avcodec_send_packet` -22; repeat a short decode on a GPU without the flag as a regression check.
