// SPDX-License-Identifier: GPL-3.0-only
#include "framedoubler/sink/ImageExportSink.h"

#include <filesystem>
#include <memory>
#include <webp/encode.h>

namespace framedoubler::sink {
namespace {
bool saveWebp(const std::wstring& path, const RgbaImage& image) {
    const size_t count = size_t(image.width) * image.height;
    if (!count || image.width > WEBP_MAX_DIMENSION || image.height > WEBP_MAX_DIMENSION ||
        image.pixels.size() != count * 4 || std::filesystem::exists(path)) return false;

    std::vector<uint8_t> rgb(count * 3);
    for (size_t i = 0; i < count; ++i) {
        rgb[i * 3] = image.pixels[i * 4];
        rgb[i * 3 + 1] = image.pixels[i * 4 + 1];
        rgb[i * 3 + 2] = image.pixels[i * 4 + 2];
    }
    uint8_t* encoded = nullptr;
    const size_t bytes = WebPEncodeRGB(rgb.data(), int(image.width), int(image.height), int(image.width * 3), 92, &encoded);
    const std::unique_ptr<uint8_t, decltype(&WebPFree)> buffer(encoded, WebPFree);
    if (!bytes || bytes > MAXDWORD) return false;

    const auto partial = path + L".partial";
    const HANDLE file = CreateFileW(partial.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool complete = WriteFile(file, buffer.get(), DWORD(bytes), &written, nullptr) && written == bytes;
    CloseHandle(file);
    if (complete && MoveFileExW(partial.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(partial.c_str());
    return false;
}
}

bool saveScreenshot(const std::wstring& path, const RgbaImage& raw, DXGI_FORMAT format) {
    const auto extension = std::filesystem::path(path).extension();
    const bool jpeg = extension == L".jpg" || extension == L".jpeg";
    const bool webp = extension == L".webp";
    if (!jpeg && !webp && extension != L".png") return false;

    RgbaImage sdr;
    const bool hdr = format != DXGI_FORMAT_R8G8B8A8_UNORM;
    if (hdr && !toneMapScreenshot(raw, format, sdr)) return false;
    const auto& image = hdr ? sdr : raw;
    return webp ? saveWebp(path, image) : saveImage(path, image, jpeg, ImageAlpha::Opaque);
}

bool saveScreenshot(const std::wstring& path, gfx::D3D12DeviceContext& context,
                    gfx::CommandSlotRing& ring, ID3D12Resource* texture) {
    RgbaImage pixels;
    return texture && readImagePixels(context, ring, texture, pixels) &&
        saveScreenshot(path, pixels, texture->GetDesc().Format);
}
} // namespace framedoubler::sink
