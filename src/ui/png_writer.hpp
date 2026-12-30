#pragma once
// The PngWriter of the app: liteui's encoder, which writes to a temporary file
// and renames it, so a failed export leaves no half file.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include "liteui.hpp"
#include "core/raster/render.hpp"

inline bool writePng(const std::string& path, const raster::Image& image)
{
    ImageBuffer buffer;
    buffer.width = static_cast<std::uint32_t>(image.width);
    buffer.height = static_cast<std::uint32_t>(image.height);
    buffer.rowStride = static_cast<std::size_t>(image.width) * 4;
    buffer.format = PixelFormat::RGBA8_UNORM;
    buffer.pixels.resize(image.rgba.size());
    std::memcpy(buffer.pixels.data(), image.rgba.data(), image.rgba.size());
    return liteui_image::encodePng(path, buffer);
}
