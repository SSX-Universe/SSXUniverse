// The films of SSX Tricky's screens (DATA/VIDEO/*.SSS), as the decomp plays them: cMovieNode (object/railmannode.cpp),
// cVideoStreamMan and ShapeUnpack (shape/cmn/unpackf.cpp). A file is one packed picture after another.
#include "film.h"

#include "main/gamedata.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace ssx::online::tricky {
namespace {

u32 Word(std::span<const u8> d, size_t at) { return d[at] | static_cast<u32>(d[at + 1]) << 8 | static_cast<u32>(d[at + 2]) << 16 | static_cast<u32>(d[at + 3]) << 24; }

// s3DecodeRow: its colours between two are at three eighths, not at a third.
void Block(const u8* from, Image& to, u32 left, u32 top) {
  const int c0 = from[0] | from[1] << 8, c1 = from[2] | from[3] << 8;
  std::array<int, 4> colours{c0, c1, 0, 0};
  const auto mix = [&](int a, int b, int shift) {
    int out = 0;
    for (const int part : {0xF800, 0x7E0, 0x1F}) out |= (((c0 & part) * a + (c1 & part) * b) >> shift) & part;
    return out;
  };
  const bool four = c0 > c1;
  if (four) colours[2] = mix(5, 3, 3), colours[3] = mix(3, 5, 3);
  else colours[2] = mix(1, 1, 1);
  for (u32 y = 0; y < 4; ++y) {
    for (u32 x = 0; x < 4; ++x) {
      const int which = from[4 + y] >> (x * 2) & 3, c = colours[static_cast<size_t>(which)];
      u8* out = &to.rgba[((top + y) * to.width + left + x) * 4];
      const int r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
      out[0] = static_cast<u8>(r << 3 | r >> 2), out[1] = static_cast<u8>(g << 2 | g >> 4), out[2] = static_cast<u8>(b << 3 | b >> 2);
      out[3] = !four && which == 3 ? 0 : 255;
    }
  }
}

}  // namespace

std::vector<Image> DecodeFilm(std::span<const u8> file) {
  constexpr size_t kHead = 8, kShapeHead = 16, kMostPictures = 2048;
  constexpr u8 kDxt1 = 0x60;
  std::vector<Image> pictures;
  for (size_t at = 0; at + kHead + kShapeHead <= file.size() && pictures.size() < kMostPictures;) {
    if (std::memcmp(&file[at], "SSSF", 4) != 0) break;
    const size_t size = Word(file, at + 4);  // with its head
    if (size < kHead + kShapeHead || size > file.size() - at) break;
    const std::span<const u8> shape = file.subspan(at + kHead, size - kHead);
    at += size;
    const u32 width = shape[4] | static_cast<u32>(shape[5]) << 8, height = shape[6] | static_cast<u32>(shape[7]) << 8;
    if (shape[0] != kDxt1 || width == 0 || height == 0 || width > 1024 || height > 1024 || width % 4 != 0 || height % 4 != 0) break;
    if (shape.size() - kShapeHead < static_cast<size_t>(width) * height / 2) break;
    Image picture{.width = width, .height = height, .rgba = std::vector<u8>(static_cast<size_t>(width) * height * 4)};
    const u8* block = &shape[kShapeHead];
    for (u32 y = 0; y < height; y += 4) {
      for (u32 x = 0; x < width; x += 4, block += 8) Block(block, picture, x, y);
    }
    if (!pictures.empty() && (width != pictures[0].width || height != pictures[0].height)) break;
    pictures.push_back(std::move(picture));
  }
  return pictures;
}

std::string FilmOf(int venue) {
  const char* name = nullptr;
  switch (venue) {  // the others share one that the disc hasn't got
    case game::kVenueGaribaldi: name = "JGARI"; break;
    case game::kVenueSnowdream: name = "JSNOW"; break;
    case game::kVenueElysiumAlps: name = "JELYSIUM"; break;
    case game::kVenueMesablanca: name = "JMESA"; break;
    case game::kVenueMerquryCity: name = "JMERQUER"; break;
    case game::kVenueAlohaIceJam: name = "JALOHA"; break;
    case game::kVenuePipedream: name = "JPIPE"; break;
    case game::kVenueTokyoMegaplex: name = "JMEGAPLE"; break;
    case game::kVenueAlaska: name = "JALASKA"; break;
    default: name = "JUMBO"; break;
  }
  return name;
}

std::vector<Image> ReadFilm(const std::string& filesDir, const std::string& name) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/VIDEO/" + name + ".SSS"), bytes)) return {};
  return DecodeFilm(bytes);
}

}  // namespace ssx::online::tricky
