#include "ssx/games/ssx3/lui.h"

#include "ssx/games/common/ea_refpack.h"

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <span>

namespace ssx::games::ssx3 {
namespace {

constexpr u32 kVisible = 0x200;     // tUIBaseObject::mBaseFlags
constexpr u32 kAnchorShift = 10;  // tUIBaseObject::mBaseFlags; retail uses no bit above 9
constexpr u32 kAnchorMask = 7u << kAnchorShift;

// tUIBaseObject::mTag
constexpr u16 kGroup = 0x10, kIcon = 0x11, kMenu = 0x13, kPair = 0x15, kText = 0x17, kVector = 0x18;
constexpr u8 kPacketAnim = 0x20, kPacketSetPos = 0x21;  // tUIKCPBase::mTag

using Channels = std::vector<std::pair<int, float>>;  // channel, value

// Names the files only have as hashes, so these are the hashes themselves, all from the NTSC-U disc's FE.LUI.
// The menus' frame, in 47 of its 76 screens under the same names:
constexpr u32 kFrame = 0x0a7f2263;       // group: the orange frame down the left and along the bottom, the help bar
constexpr u32 kThreeTexture = 0x007af8b5; // the big orange 3
constexpr u32 kLogo = 0x0aba3a9f;        // the logo in the top right corner
constexpr u32 kHeaderDot = 0x0a791585;   // beside the title
constexpr u32 kHeaderLine = 0x00acd7a5;  // from the title to the logo
constexpr u32 kHeaderEnd = 0x0cf89245;   // from the logo to the edge
constexpr u32 kHelpBar = 0x01702662;     // in the frame's group in most screens
constexpr u32 kLoadingTrail = 0x08804894;  // the trail that crosses the loading screens
constexpr u32 kMountainTexture = 0x000074ae;                  // the mountains behind the menus
constexpr u32 kFlakeTextures[] = {0x02e8e267, 0x0f97a867};  // the snowflakes
// The metal trim of the in-race menus (OV.LUI, PDATemplate): at the top and bottom, in pieces.
constexpr u32 kTrimLeft[] = {0x0d5d60b4, 0x00006d43, 0x055b6514};
constexpr u32 kTrimMiddle[] = {0x0bd5d754, 0x00006d42, 0x0655b714};  // plain enough to widen
constexpr u32 kTrimRight[] = {0x05dc4a54, 0x00006d41, 0x05bc1154,
                              0x072fdfb3, 0x093e3fd4,   // groups: the lights and the temperature on the top one
                              0x03a64367};              // the logo in front of the mountains

// Little-endian reads that stay inside the data: one outside gives 0 and clears `ok`, which loops over counts from the
// file check so that a damaged one can't keep them going.
struct Reader {
  std::span<const u8> d;
  mutable bool ok = true;
  bool Has(size_t at, size_t n) const {
    if (at > d.size() || n > d.size() - at) ok = false;
    return ok;
  }
  u8 U8(size_t at) const { return Has(at, 1) ? d[at] : u8{0}; }
  u16 U16(size_t at) const { return Has(at, 2) ? static_cast<u16>(d[at] | (d[at + 1] << 8)) : u16{0}; }
  i16 I16(size_t at) const { return static_cast<i16>(U16(at)); }
  u32 U32(size_t at) const { return u32{U16(at)} | (u32{U16(at + 2)} << 16); }
};

void Put32(std::vector<u8>& d, size_t at, u32 v) {
  for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i));
}

struct Extent {
  float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

struct Element {
  u16 tag = 0;
  u32 name = 0;
  size_t at = 0;  // of its record
  int parent = -1;
  bool placed = false;
  float x = 0, y = 0;           // where the screen first puts it, in its parent
  float endX = 0, endY = 0;     // and last
  std::vector<Extent> extents;  // what it covers (in its parent) each time the screen sets it
  LuiAnchor anchor = LuiAnchor::None;
};

// Where the screen's keyframes put an element: channels 0, 1 position, 6, 7 size, 9, 10 scale (%), and for a
// vector shape nine per vertex from 21, starting with x and y (cUIThing and cUIVector::setChannelDataKCP).
void Place(const Channels& channels, Element& e) {
  float pos[2] = {0, 0}, size[2] = {0, 0}, scale[2] = {1, 1};
  float lo[2], hi[2];
  std::fill(std::begin(lo), std::end(lo), std::numeric_limits<float>::max());
  std::fill(std::begin(hi), std::end(hi), std::numeric_limits<float>::lowest());
  for (const auto& [channel, value] : channels) {
    if (channel == 0 || channel == 1) {
      pos[channel] = value;
      (channel == 0 ? e.endX : e.endY) = value;
    }
    else if (channel == 6 || channel == 7) size[channel - 6] = value;
    else if (channel == 9 || channel == 10) scale[channel - 9] = value / 100.0f;
    else if (channel >= 21 && (channel - 21) % 9 < 2) {
      const int axis = (channel - 21) % 9;
      lo[axis] = std::min(lo[axis], value);
      hi[axis] = std::max(hi[axis], value);
    }
  }
  if (!e.placed) {
    e.placed = true;
    e.x = pos[0];
    e.y = pos[1];
  }
  if (e.tag == kVector) {
    if (lo[0] > hi[0] || lo[1] > hi[1]) return;
    e.extents.push_back({pos[0] + lo[0] * scale[0], pos[1] + lo[1] * scale[1], pos[0] + hi[0] * scale[0], pos[1] + hi[1] * scale[1]});
  } else {
    e.extents.push_back({pos[0], pos[1], pos[0] + size[0] * scale[0], pos[1] + size[1] * scale[1]});
  }
}

// The animations of a file (tUIAnimationBlock), by name: where each one ends, for the elements a screen places with
// one rather than at once.
std::map<u32, Channels> ReadAnimations(const Reader& r, size_t block) {
  std::map<u32, Channels> out;
  const u32 count = r.U32(block);
  size_t at = block + 4;
  for (u32 i = 0; i < count && r.ok; ++i) {
    const u32 channels = r.U32(at + 4), size = r.U32(at + 12);
    Channels& ends = out[r.U32(at + 8)];
    size_t channel = at + 16;
    for (u32 c = 0; c < channels && r.ok; ++c) {
      const u16 keys = r.U16(channel + 6);
      if (keys) ends.emplace_back(r.U16(channel + 2), r.I16(channel + 8 + size_t{keys} * 4 - 2));
      channel += std::max<u16>(r.U16(channel + 4), 8);
    }
    at += std::max<u32>(size, 16);
  }
  return out;
}

// One screen, unpacked (tUIScreenHeader: name, then the objects', keyframes' and animations' offsets).
class Screen {
public:
  Screen(std::span<const u8> data, const std::map<u32, Channels>& animations) : r_{data} {
    const u32 objects = r_.U32(4), frames = r_.U32(8);
    const u32 count = r_.U32(objects);
    size_t at = size_t{objects} + 4;
    std::map<u32, int> byName;
    for (u32 i = 0; i < count && r_.ok; ++i) {
      Element e;
      e.tag = r_.U16(at);
      const u16 size = r_.U16(at + 2);
      e.name = r_.U32(at + 4);
      e.at = at;
      if (size < 0x20 || !r_.Has(at, size)) {
        r_.ok = false;
        return;
      }
      // Groups take in elements that come before them.
      if (e.tag == kGroup || e.tag == kMenu) {
        const u32 children = e.tag == kGroup ? r_.U32(at + 0x20) : r_.U8(at + 0x20);
        for (u32 c = 0; c < children && r_.ok; ++c) Adopt(byName, r_.U32(at + 0x24 + size_t{c} * 4), static_cast<int>(i));
      } else if (e.tag == kPair) {
        Adopt(byName, r_.U32(at + 0x20), static_cast<int>(i));
        Adopt(byName, r_.U32(at + 0x24), static_cast<int>(i));
      }
      byName[e.name] = static_cast<int>(i);
      elements_.push_back(std::move(e));
      at += size;
    }
    const u32 frameCount = r_.U32(frames);
    at = size_t{frames} + 4;
    for (u32 f = 0; f < frameCount && r_.ok; ++f) {
      const u32 size = r_.U32(at + 4);
      const u16 packets = r_.U16(at + 10);
      size_t packet = at + 12;
      for (u16 p = 0; p < packets && r_.ok; ++p) {
        const u8 tag = r_.U8(packet);
        if (tag == kPacketSetPos) {
          const auto it = byName.find(r_.U32(packet + 4));
          Channels channels;
          const u32 n = r_.U32(packet + 8);
          for (u32 c = 0; c < n && r_.ok; ++c) {
            channels.emplace_back(r_.I16(packet + 12 + size_t{c} * 4), r_.I16(packet + 14 + size_t{c} * 4));
            if (channels.back().first == 1) heights_.emplace_back(r_.U32(packet + 4), packet + 14 + size_t{c} * 4);
          }
          if (it != byName.end()) Place(channels, elements_[static_cast<size_t>(it->second)]);
        } else if (tag == kPacketAnim) {
          const auto animation = animations.find(r_.U32(packet + 4));
          const auto it = byName.find(r_.U32(packet + 8));
          if (it != byName.end() && animation != animations.end() && MovesX(animation->second)) {
            Place(animation->second, elements_[static_cast<size_t>(it->second)]);
          }
        }
        const u16 packetSize = r_.U16(packet + 2);
        if (packetSize < 4) r_.ok = false;
        packet += packetSize;
      }
      if (size < 12) r_.ok = false;
      at += size;
    }
  }

  bool Valid() const { return r_.ok; }

  bool HasFrame() const {
    return std::any_of(elements_.begin(), elements_.end(), [](const Element& e) { return e.name == kFrame; });
  }

  // `frontEnd`: the file is the front end's, whose map screen goes over one that has the menus' frame.
  void Anchor(bool frontEnd) {
    const bool map = frontEnd && r_.U32(0) == LuiHash("Map");
    if (HasFrame() || map) AnchorFrame();
    if (r_.U32(0) == LuiHash("PDATemplate")) AnchorTrim();
    for (Element& e : elements_) {
      if (e.tag == kIcon && !Anchored(e)) AnchorIcon(e);
    }
    for (Element& e : elements_) {
      if (e.tag == kVector && !Anchored(e)) AnchorShape(e);
    }
  }

  // Writes the anchors into the screen's data. Returns how many there are.
  int Write(std::vector<u8>& data) const {
    int count = 0;
    for (const Element& e : elements_) {
      if (e.anchor == LuiAnchor::None) continue;
      Put32(data, e.at + 8, (r_.U32(e.at + 8) & ~kAnchorMask) | (static_cast<u32>(e.anchor) << kAnchorShift));
      ++count;
    }
    return count;
  }

  // Takes entries off the menus. Online, whose servers are gone, off the main menu; and off the Options screen the
  // options, which are in the launcher (port/game/options_native.cpp), so that saving, loading, cheat codes and the
  // credits are left, moved up into the space.
  void HideEntries(std::vector<u8>& data) const {
    if (r_.U32(0) == LuiHash("07main_men")) {
      Hide(data, std::array{LuiHash("5online")});
    } else if (r_.U32(0) == LuiHash("18options")) {
      const std::array gone = {LuiHash("1"), LuiHash("2"), LuiHash("3"), LuiHash("4")};  // game, sound, controller, HUD
      // Only from where the disc has them: doing it again moves nothing.
      const auto shown = [&](const Element& e) { return e.name == gone[0] && (r_.U32(e.at + 8) & kVisible) != 0; };
      if (std::none_of(elements_.begin(), elements_.end(), shown)) return;
      Hide(data, gone);
      constexpr int kRow = 20;  // from one entry to the next
      for (const u32 name : {LuiHash("Menu"), LuiHash("hl")}) MoveY(data, name, -kRow * static_cast<int>(gone.size()));
    }
  }

private:
  // Out of the menus' lists, so that nothing can select them, and out of sight. The elements stay, as the game's code
  // looks them up.
  void Hide(std::vector<u8>& data, std::span<const u32> names) const {
    const auto hidden = [&](u32 name) { return std::find(names.begin(), names.end(), name) != names.end(); };
    for (const Element& e : elements_) {
      if (hidden(e.name)) Put32(data, e.at + 8, r_.U32(e.at + 8) & ~kVisible);
      if (e.tag != kMenu) continue;
      const u8 count = r_.U8(e.at + 0x20);
      u8 kept = 0;
      for (u8 c = 0; c < count; ++c) {
        const u32 child = r_.U32(e.at + 0x24 + size_t{c} * 4);
        if (!hidden(child)) Put32(data, e.at + 0x24 + size_t{kept++} * 4, child);
      }
      data[e.at + 0x20] = kept;
    }
  }

  // Moves an element everywhere the screen puts it.
  void MoveY(std::vector<u8>& data, u32 name, int by) const {
    for (const auto& [element, at] : heights_) {
      if (element != name) continue;
      const int y = r_.I16(at) + by;
      data[at] = static_cast<u8>(y);
      data[at + 1] = static_cast<u8>(y >> 8);
    }
  }

  // Others only fade or change colour.
  static bool MovesX(const Channels& channels) {
    return std::any_of(channels.begin(), channels.end(), [](const auto& c) { return c.first == 0; });
  }

  void Adopt(const std::map<u32, int>& byName, u32 name, int parent) {
    const auto it = byName.find(name);
    if (it != byName.end()) elements_[static_cast<size_t>(it->second)].parent = parent;
  }

  const Element* Parent(const Element& e) const { return e.parent < 0 ? nullptr : &elements_[static_cast<size_t>(e.parent)]; }

  // Whether it or a group it is in has an anchor: one inside another would move things twice.
  bool Anchored(const Element& e) const {
    for (const Element* p = &e; p; p = Parent(*p)) {
      if (p->anchor != LuiAnchor::None) return true;
    }
    return false;
  }

  // The extent on the screen, with the groups it is in where they start or end up.
  Extent OnScreen(const Element& e, Extent x, bool end = false) const {
    for (const Element* p = Parent(e); p; p = Parent(*p)) {
      const float dx = end ? p->endX : p->x, dy = end ? p->endY : p->y;
      x.x0 += dx;
      x.x1 += dx;
      x.y0 += dy;
      x.y1 += dy;
    }
    return x;
  }

  void AnchorIcon(Element& e) {
    const u32 texture = r_.U32(e.at + 0x24);
    if (texture == kFlakeTextures[0] || texture == kFlakeTextures[1]) {
      // Snowflakes fly from just outside one side of the screen to the other, behind every menu.
      e.anchor = LuiAnchor::Spread;
      return;
    }
    if (e.name == LuiHash("indicator")) {
      e.anchor = LuiAnchor::Inside;
      return;
    }
    if (e.extents.empty()) return;
    const Extent x = OnScreen(e, e.extents.front());
    if (x.x1 - x.x0 >= 560.0f) return;  // such as the mountain map, with markers on it
    // The mountains, and pictures in a bottom corner.
    const bool corner = x.y1 >= 470.0f && x.y0 < 470.0f;
    if (texture == kMountainTexture) e.anchor = x.x0 + x.x1 < 640.0f ? LuiAnchor::Left : LuiAnchor::Right;
    else if (corner && x.x0 <= 4.0f && x.x1 > 4.0f) e.anchor = LuiAnchor::Left;
    else if (corner && x.x1 >= 636.0f && x.x0 < 636.0f) e.anchor = LuiAnchor::Right;
  }

  // The menus' shared frame: what is at the left and along the bottom moves left, with the text on it, and the logo right.
  void AnchorFrame() {
    for (Element& e : elements_) {
      const Element* parent = Parent(e);
      const bool inFrame = parent && parent->name == kFrame;
      if (e.tag == kIcon && r_.U32(e.at + 0x24) == kThreeTexture) {
        if (e.extents.empty()) continue;
        const Extent x = OnScreen(e, e.extents.front());  // on the left or the right, by the screen
        e.anchor = x.x0 + x.x1 < 640.0f ? LuiAnchor::Left : LuiAnchor::Right;
        continue;
      }
      switch (e.name) {
      case kHeaderDot: e.anchor = LuiAnchor::Left; continue;
      case kLogo:
      case kHeaderEnd: e.anchor = LuiAnchor::Right; continue;
      case kHeaderLine: e.anchor = LuiAnchor::Stretch; continue;
      case kLoadingTrail: e.anchor = LuiAnchor::Spread; continue;
      case kHelpBar:  // a longer one, which takes up the whole width, is left to AnchorShape
        if (!e.extents.empty() && OnScreen(e, e.extents.front()).x1 < 500.0f) e.anchor = LuiAnchor::Left;
        continue;
      default: break;
      }
      if (inFrame) {
        // A panel behind a list keeps its far side by the list.
        e.anchor = IsPanel(e) ? LuiAnchor::Edges : LuiAnchor::Left;
        continue;
      }
      const bool top = !parent || parent->name == LuiHash("feart");  // the front end's half of the map screen
      if (!top || !e.placed || e.name == kFrame || (e.tag != kGroup && e.tag != kText)) continue;
      const bool title = e.tag == kText && e.y < 60.0f && e.x < 200.0f;
      // Help text and the buttons beside it; loading progress. Not the dashed lines that wait there to slide in.
      const bool bottom = e.y >= 365.0f && e.y < 445.0f && e.x > -100.0f;
      if (bottom && e.x >= 480.0f) e.anchor = LuiAnchor::Right;
      else if (title || bottom || OnFrame(e.x, e.y)) e.anchor = LuiAnchor::Left;
    }
  }

  void AnchorTrim() {
    const auto set = [this](std::span<const u32> names, LuiAnchor anchor) {
      for (Element& e : elements_) {
        if (std::find(names.begin(), names.end(), e.name) != names.end()) e.anchor = anchor;
      }
    };
    set(kTrimLeft, LuiAnchor::Left);
    set(kTrimMiddle, LuiAnchor::Stretch);
    set(kTrimRight, LuiAnchor::Right);
  }

  static bool IsPanel(const Element& e) {
    if (e.tag != kVector || e.extents.empty()) return false;
    const Extent& x = e.extents.front();
    return x.x1 - x.x0 >= 150.0f && x.y1 - x.y0 >= 150.0f;
  }

  // Whether a point is on one of the frame's panels.
  bool OnFrame(float x, float y) const {
    for (const Element& e : elements_) {
      const Element* parent = Parent(e);
      if (!IsPanel(e) || !parent || parent->name != kFrame) continue;
      for (const Extent& extent : e.extents) {
        const Extent s = OnScreen(e, extent);
        if (x >= s.x0 && x < s.x1 && y >= s.y0 && y < s.y1) return true;
      }
    }
    return false;
  }

  // Shapes that reach a side of the screen: backgrounds and what dims the screen behind a pop-up, and the fades, panels
  // and bars that come in from one side.
  void AnchorShape(Element& e) {
    for (const Extent& extent : e.extents) {
      for (const bool end : {false, true}) {
        const Extent x = OnScreen(e, extent, end);
        if (end && x.x1 - x.x0 < 100.0f) continue;  // not icons parked beside the screen
        const bool left = x.x0 <= 4.0f && x.x1 > 4.0f, right = x.x1 >= 636.0f && x.x0 < 636.0f;
        if (left || right) e.anchor = LuiAnchor::Edges;
      }
    }
  }

  Reader r_;
  std::vector<Element> elements_;
  std::vector<std::pair<u32, size_t>> heights_;  // every y that the keyframes set: whose, and where in the data
};

// tUIHeaderBlock: "IYF\0", a version, then the offsets of the animations, screens, textures and fonts. The screens'
// block holds their number, a name and an offset (from the block) for each, then the screens, RefPack-compressed.
// Returns the number of anchors, or -1.
int Anchor(const std::vector<u8>& in, std::vector<u8>& out) {
  const Reader r{in};
  if (r.U32(0) != 0x00465949) return -1;
  constexpr size_t kOffsets[] = {0x08, 0x0C, 0x10, 0x14};
  const u32 block = r.U32(0x0C);
  size_t next = in.size();
  for (size_t o : kOffsets) {
    if (r.U32(o) > block) next = std::min<size_t>(next, r.U32(o));
  }
  const u32 count = r.U32(block);
  if (!r.Has(block, 4 + size_t{count} * 8) || next > in.size()) return -1;

  const std::map<u32, Channels> animations = ReadAnimations(r, r.U32(0x08));
  if (!r.ok) return -1;

  struct Packed {
    u32 entry, offset;
  };
  std::vector<Packed> screens;
  for (u32 i = 0; i < count; ++i) screens.push_back({i, r.U32(size_t{block} + 8 + size_t{i} * 8)});
  std::stable_sort(screens.begin(), screens.end(), [](const Packed& a, const Packed& b) { return a.offset < b.offset; });

  out.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(size_t{block} + 4 + size_t{count} * 8));
  const bool frontEnd = std::any_of(screens.begin(), screens.end(), [&](const Packed& s) {
    return r.U32(size_t{block} + 4 + size_t{s.entry} * 8) == LuiHash("femap_template");
  });
  int anchors = 0;
  for (const Packed& s : screens) {
    const size_t at = size_t{block} + s.offset;
    if (at >= next) return -1;
    std::vector<u8> data;
    if (!common::RefPackDecompress(std::span(in).subspan(at, next - at), data)) return -1;
    std::vector<u8> changed = data;
    Screen screen(data, animations);
    if (!screen.Valid()) return -1;
    screen.Anchor(frontEnd);
    anchors += screen.Write(changed);
    screen.HideEntries(changed);
    Put32(out, size_t{block} + 8 + size_t{s.entry} * 8, static_cast<u32>(out.size() - block));
    const std::vector<u8> packed = common::RefPackCompress(changed);
    out.insert(out.end(), packed.begin(), packed.end());
    while (out.size() % 4) out.push_back(0);
  }
  while (out.size() % 16 != next % 16) out.push_back(0);  // what follows keeps its alignment
  const u32 moved = static_cast<u32>(out.size() - next);
  out.insert(out.end(), in.begin() + static_cast<std::ptrdiff_t>(next), in.end());
  for (size_t o : kOffsets) {
    if (r.U32(o) > block) Put32(out, o, r.U32(o) + moved);
  }
  return anchors;
}

}  // namespace

u32 LuiHash(std::string_view name) {
  u32 hash = 0;
  for (char c : name) {
    hash = (hash << 4) + static_cast<u8>(c);
    if (const u32 top = hash & 0xF0000000u) hash = (hash ^ (top >> 23)) ^ top;
  }
  return hash;
}

int AnchorLui(std::vector<u8>& file, std::string* error) {
  std::vector<u8> out;
  const int anchors = Anchor(file, out);
  if (anchors >= 0) file = std::move(out);
  else if (error) *error = "not a UI layout this version understands";
  return anchors;
}

}  // namespace ssx::games::ssx3
