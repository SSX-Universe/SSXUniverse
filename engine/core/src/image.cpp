#include "ssx/core/image.h"

#include <algorithm>
#include <cstring>

namespace ssx {

Image Crop(const Image& src, u32 x, u32 y, u32 width, u32 height) {
  Image out;
  if (x >= src.width || y >= src.height) return out;
  width = std::min(width, src.width - x);
  height = std::min(height, src.height - y);
  out.width = width;
  out.height = height;
  out.rgba.resize(static_cast<size_t>(width) * height * 4);
  for (u32 row = 0; row < height; ++row) {
    std::memcpy(out.rgba.data() + static_cast<size_t>(row) * width * 4,
                src.rgba.data() + (static_cast<size_t>(y + row) * src.width + x) * 4, static_cast<size_t>(width) * 4);
  }
  return out;
}

Rect VisibleBounds(const Image& image, const Rect& region, u8 threshold) {
  const int x0 = std::clamp(static_cast<int>(region.x), 0, static_cast<int>(image.width));
  const int y0 = std::clamp(static_cast<int>(region.y), 0, static_cast<int>(image.height));
  const int x1 = std::clamp(static_cast<int>(region.Right()), 0, static_cast<int>(image.width));
  const int y1 = std::clamp(static_cast<int>(region.Bottom()), 0, static_cast<int>(image.height));
  int minX = x1, minY = y1, maxX = -1, maxY = -1;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (image.rgba[(static_cast<size_t>(y) * image.width + x) * 4 + 3] > threshold) {
        minX = std::min(minX, x);
        minY = std::min(minY, y);
        maxX = std::max(maxX, x);
        maxY = std::max(maxY, y);
      }
    }
  }
  if (maxX < 0) return {};
  return Rect(static_cast<float>(minX), static_cast<float>(minY), static_cast<float>(maxX - minX + 1),
              static_cast<float>(maxY - minY + 1));
}

std::vector<u8> EncodeTga(const Image& image) {
  std::vector<u8> out(18 + image.rgba.size());
  out[2] = 2;  // uncompressed true-colour
  out[12] = static_cast<u8>(image.width);
  out[13] = static_cast<u8>(image.width >> 8);
  out[14] = static_cast<u8>(image.height);
  out[15] = static_cast<u8>(image.height >> 8);
  out[16] = 32;
  out[17] = 0x28;  // 8 alpha bits, top-left origin
  u8* dst = out.data() + 18;
  for (size_t i = 0; i < image.rgba.size(); i += 4) {  // TGA stores BGRA
    dst[i] = image.rgba[i + 2];
    dst[i + 1] = image.rgba[i + 1];
    dst[i + 2] = image.rgba[i];
    dst[i + 3] = image.rgba[i + 3];
  }
  return out;
}

bool DecodeTga(std::span<const u8> d, Image& out) {
  if (d.size() < 18) return false;
  const u8 idLength = d[0];
  const u8 colorMapType = d[1];
  const u8 type = d[2];
  const u32 width = d[12] | (d[13] << 8);
  const u32 height = d[14] | (d[15] << 8);
  const u8 bpp = d[16];
  const bool topLeft = (d[17] & 0x20) != 0;
  if (colorMapType != 0 || type != 2 || (bpp != 24 && bpp != 32) || width == 0 || height == 0) return false;
  const size_t bytesPerPixel = bpp / 8;
  const size_t offset = 18 + idLength;
  if (d.size() < offset + static_cast<size_t>(width) * height * bytesPerPixel) return false;

  out.width = width;
  out.height = height;
  out.rgba.resize(static_cast<size_t>(width) * height * 4);
  for (u32 y = 0; y < height; ++y) {
    const u32 srcRow = topLeft ? y : height - 1 - y;
    for (u32 x = 0; x < width; ++x) {
      const u8* s = d.data() + offset + (static_cast<size_t>(srcRow) * width + x) * bytesPerPixel;
      u8* p = out.rgba.data() + (static_cast<size_t>(y) * width + x) * 4;
      p[0] = s[2];
      p[1] = s[1];
      p[2] = s[0];
      p[3] = bytesPerPixel == 4 ? s[3] : 255;
    }
  }
  return true;
}

bool LayOver(Image& under, const Image& over, bool whole, u8 solid) {
  if (under.Empty() || over.Empty()) return false;
  const u32 width = std::max(under.width, over.width), height = std::max(under.height, over.height);
  under = Scaled(under, width, height);
  under.detail.reset();
  const Image scaled = over.width != width || over.height != height ? Scaled(over, width, height) : Image{};
  const std::vector<u8>& from = scaled.Empty() ? over.rgba : scaled.rgba;
  bool clear = false;  // anywhere
  for (size_t i = 3; whole && !clear && i < from.size(); i += 4) clear = from[i] != 255;
  for (size_t i = 0; i < from.size(); i += 4) {
    const u32 much = whole ? 255 : from[i + 3];
    for (size_t c = 0; c < 3; ++c) under.rgba[i + c] = static_cast<u8>((under.rgba[i + c] * (255 - much) + from[i + c] * much + 127) / 255);
    if (clear) under.rgba[i + 3] = static_cast<u8>((u32{from[i + 3]} * solid + 127) / 255);
  }
  return clear;
}

Image Scaled(const Image& from, u32 width, u32 height) {
  if (from.width == width && from.height == height) return from;
  Image out{width, height, {}};
  out.rgba.resize(size_t{width} * height * 4);
  // Which two pixels a place is between, and how far on the way to the second, of 256.
  struct Between {
    u32 a = 0, b = 0, t = 0;
  };
  const auto places = [](u32 to, u32 of) {
    std::vector<Between> all(to);
    for (u32 i = 0; i < to; ++i) {
      const float at = std::clamp((static_cast<float>(i) + 0.5f) * static_cast<float>(of) / static_cast<float>(to) - 0.5f, 0.0f, static_cast<float>(of - 1));
      const u32 first = static_cast<u32>(at);
      all[i] = {first, std::min(first + 1, of - 1), static_cast<u32>((at - static_cast<float>(first)) * 256.0f)};
    }
    return all;
  };
  const std::vector<Between> across = places(width, from.width), down = places(height, from.height);
  u8* to = out.rgba.data();
  for (const Between& v : down) {
    const u8* const upper = &from.rgba[size_t{v.a} * from.width * 4];
    const u8* const lower = &from.rgba[size_t{v.b} * from.width * 4];
    for (const Between& u : across) {
      for (size_t c = 0; c < 4; ++c) {
        const u32 above = upper[u.a * 4 + c] * (256 - u.t) + upper[u.b * 4 + c] * u.t, below = lower[u.a * 4 + c] * (256 - u.t) + lower[u.b * 4 + c] * u.t;
        *to++ = static_cast<u8>((above * (256 - v.t) + below * v.t + 32768) >> 16);
      }
    }
  }
  return out;
}

}  // namespace ssx
