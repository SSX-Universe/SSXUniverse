#include "ssx/platform/png.h"

#include <SDL3/SDL.h>

#include <cstring>

namespace ssx::platform {

bool DecodePng(std::span<const u8> file, u32 longest, Image& out) {
  out = {};
  // The signature, then the header's length, name, width and height.
  constexpr u8 kStart[] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13, 'I', 'H', 'D', 'R'};
  if (file.size() < sizeof(kStart) + 8 || std::memcmp(file.data(), kStart, sizeof(kStart)) != 0) return false;
  const auto big = [&](size_t at) { return (u32{file[at]} << 24) | (u32{file[at + 1]} << 16) | (u32{file[at + 2]} << 8) | u32{file[at + 3]}; };
  const u32 width = big(16), height = big(20);
  if (width == 0 || height == 0 || width > longest || height > longest) return false;

  SDL_Surface* const read = SDL_LoadPNG_IO(SDL_IOFromConstMem(file.data(), file.size()), true);
  SDL_Surface* const rgba = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32) : nullptr;
  SDL_DestroySurface(read);
  if (!rgba) return false;
  out.width = static_cast<u32>(rgba->w), out.height = static_cast<u32>(rgba->h);
  out.rgba.resize(static_cast<size_t>(out.width) * out.height * 4);
  for (u32 y = 0; y < out.height; ++y) {
    std::memcpy(out.rgba.data() + static_cast<size_t>(y) * out.width * 4, static_cast<const u8*>(rgba->pixels) + static_cast<size_t>(y) * static_cast<size_t>(rgba->pitch), static_cast<size_t>(out.width) * 4);
  }
  SDL_DestroySurface(rgba);
  return true;
}

}  // namespace ssx::platform
