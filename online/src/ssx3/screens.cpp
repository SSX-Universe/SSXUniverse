#include "screens.h"

#include "bx/hashname.h"
#include "bytes.h"
#include "ssx/games/common/ea_refpack.h"

#include <vector>

namespace ssx::online::ssx3 {
namespace {

constexpr u32 kMost = 4096;  // of anything in a screen; the game's have a few hundred at most

// Whether the animations (tUIAnimationBlock) stay within what they say they are.
bool SoundAnimations(const Bytes& d) {
  const u32 count = d.U32(0);
  size_t at = 4;
  for (u32 i = 0; i < count; ++i) {
    const u32 channels = d.U32(at + 4), size = d.U32(at + 12);
    if (!d.Has(at, 16) || size < 16 || size % 4 != 0 || !d.Has(at, size) || channels > kMost || d.U16(at + 2) == 0) return false;
    size_t channel = at + 16;
    for (u32 c = 0; c < channels; ++c) {
      const size_t bytes = d.U16(channel + 4), keys = d.U16(channel + 6);
      if (channel + 8 > at + size || keys == 0 || bytes % 4 != 0 || bytes < 8 + keys * 4 || channel + bytes > at + size) return false;
      channel += bytes;
    }
    at += size;
  }
  return true;
}

// The least a record of that kind takes (tUIBaseObject::mTag); kinds that aren't made here can be anything.
bool SoundObject(const Bytes& d, size_t at, size_t size) {
  constexpr size_t kBase = 0x20;
  if (size < kBase) return false;
  switch (d.U16(at)) {
    case 0x10: return size >= kBase + 4 && d.U32(at + kBase) <= (size - kBase - 4) / 4;  // group
    case 0x11: return size >= kBase + 12;                                                // icon
    case 0x13: return size >= kBase + 4 + size_t{d.U8(at + kBase)} * 4;                  // menu
    case 0x17: return size >= kBase + 12 && d.U8(at + kBase) < 2;                        // text, in one of two fonts
    case 0x18: {                                                                         // shape
      const size_t corners = d.U8(at + kBase), triangles = d.U8(at + kBase + 1);
      if (corners > 127 || triangles > 127 || size < kBase + 4 + triangles * 3) return false;
      for (size_t i = 0; i < triangles * 3; ++i) {
        if (d.U8(at + kBase + 4 + i) >= corners) return false;
      }
      return true;
    }
    default: return true;
  }
}

// One screen, unpacked (tUIScreenHeader).
bool SoundScreen(const Bytes& d) {
  const size_t objects = d.U32(4), frames = d.U32(8);
  if (objects % 4 != 0 || frames % 4 != 0 || !d.Has(objects, 4) || !d.Has(frames, 4)) return false;
  const u32 objectCount = d.U32(objects), frameCount = d.U32(frames);
  if (objectCount > kMost || frameCount > kMost) return false;
  size_t at = objects + 4;
  for (u32 i = 0; i < objectCount; ++i) {
    const size_t size = d.U16(at + 2);
    if (size % 4 != 0 || !d.Has(at, size) || !SoundObject(d, at, size)) return false;
    at += size;
  }
  at = frames + 4;
  for (u32 i = 0; i < frameCount; ++i) {
    const size_t size = d.U32(at + 4);
    const u32 packets = d.U16(at + 10);
    if (size < 12 || size % 4 != 0 || !d.Has(at, size)) return false;
    size_t packet = at + 12;
    for (u32 p = 0; p < packets; ++p) {
      if (packet + 4 > at + size) return false;
      const u8 tag = d.U8(packet);
      const size_t bytes = d.U16(packet + 2);
      size_t least = 4;
      if (tag == 0x11 || tag == 0x12 || tag == 0x30) least = 8;
      else if (tag == 0x20) least = 16;
      else if (tag == 0x21) least = 12 + size_t{d.U32(packet + 8)} * 4;
      if (bytes < least || bytes % 4 != 0 || packet + bytes > at + size) return false;
      packet += bytes;
    }
    at += size;
  }
  return true;
}

}  // namespace

bool ReadScreens(std::span<const u8> file, std::span<const char* const> names, game::cUIEngine& out) {
  const Bytes d(file);
  const size_t animations = d.U32(8), screens = d.U32(12);
  const u32 count = d.U32(screens);
  if (!d.Has(animations, 4) || !d.Has(screens, 4) || count > kMost || !d.Has(screens + 4, size_t{count} * 8)) return false;
  if (!SoundAnimations(Bytes(d.From(animations)))) return false;
  const std::span<const u8> moves = d.From(animations);
  out.Animations.assign(moves.begin(), moves.end());
  out.mAnimBank.setData(out.Animations.data());
  out.Screens.clear();
  for (const char* name : names) {
    const u32 hash = game::GetHashValue32(name);
    for (u32 i = 0; i < count; ++i) {
      const size_t entry = screens + 4 + size_t{i} * 8;
      if (d.U32(entry) != hash) continue;
      std::span<const u8> bytes = d.From(screens + d.U32(entry + 4));
      std::vector<u8> unpacked;
      if (games::common::IsRefPack(bytes)) {
        if (!games::common::RefPackDecompress(bytes, unpacked)) return false;
        bytes = unpacked;
      }
      if (!SoundScreen(Bytes(bytes))) return false;
      out.Screens.push_back({hash, {bytes.begin(), bytes.end()}});
      break;
    }
  }
  return out.Screens.size() == names.size();
}

}  // namespace ssx::online::ssx3
