#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/ssx3/lui.h"
#include "test_framework.h"

#include <map>
#include <random>

using namespace ssx;
using namespace ssx::games;

namespace {

struct Bytes {
  std::vector<u8> d;
  void U8(u8 v) { d.push_back(v); }
  void U16(int v) { U8(static_cast<u8>(v)); U8(static_cast<u8>(v >> 8)); }
  void U32(u32 v) { U16(static_cast<int>(v & 0xFFFF)); U16(static_cast<int>(v >> 16)); }
  void Set32(size_t at, u32 v) { for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i)); }
};

// Synthetic layouts in the game's format; nothing here comes from the disc but the names' hashes.
struct TestElement {
  u16 tag;
  u32 name;
  std::vector<u32> children;             // groups
  u32 texture = 0;                       // icons
  std::vector<std::pair<int, int>> set;  // channel, value
  u32 animation = 0;                     // then moved by this one
};
constexpr u16 kGroup = 0x10, kIcon = 0x11, kMenu = 0x13, kText = 0x17, kVector = 0x18;
constexpr u32 kAnimation = 77, kSlide = 78;
constexpr u32 kFlags = 0x2C8;  // layer 8, visible and more: has to survive

std::vector<std::pair<int, int>> Box(int x0, int y0, int x1, int y1) {
  return {{0, x0}, {1, y0}, {21, 0}, {22, 0}, {30, x1 - x0}, {31, 0}, {39, x1 - x0}, {40, y1 - y0}, {48, 0}, {49, y1 - y0}};
}

std::vector<u8> MakeScreen(u32 name, const std::vector<TestElement>& elements) {
  Bytes b;
  b.U32(name);
  b.U32(16);
  b.U32(0);
  b.U32(0);
  b.U32(static_cast<u32>(elements.size()));
  for (const TestElement& e : elements) {
    const size_t start = b.d.size();
    b.U16(e.tag);
    b.U16(0);
    b.U32(e.name);
    b.U32(kFlags);
    for (int i = 0; i < 10; ++i) b.U16(0);
    if (e.tag == kGroup) {
      b.U32(static_cast<u32>(e.children.size()));
      for (u32 c : e.children) b.U32(c);
    } else if (e.tag == kMenu) {
      b.U32(static_cast<u32>(e.children.size()));  // a byte, then padding
      for (u32 c : e.children) b.U32(c);
    } else if (e.tag == kIcon) {
      b.U32(0);
      b.U32(e.texture);
      b.U32(0);
    } else {
      b.U32(0);
    }
    b.d[start + 2] = static_cast<u8>(b.d.size() - start);
  }
  b.Set32(8, static_cast<u32>(b.d.size()));
  b.U32(1);  // one keyframe that places everything
  const size_t frame = b.d.size();
  b.U32(0);
  b.U32(0);
  b.U16(0);
  const size_t packets = b.d.size();
  int count = 0;
  b.U16(0);
  for (const TestElement& e : elements) {
    if (!e.set.empty() || !e.animation) {
      b.U16(0x21);
      b.U16(static_cast<int>(12 + e.set.size() * 4));
      b.U32(e.name);
      b.U32(static_cast<u32>(e.set.size()));
      for (const auto& [channel, value] : e.set) {
        b.U16(channel);
        b.U16(value);
      }
      ++count;
    }
    if (e.animation) {
      b.U16(0x20);
      b.U16(16);
      b.U32(e.animation);
      b.U32(e.name);
      b.U32(1);
      ++count;
    }
  }
  b.d[packets] = static_cast<u8>(count);
  b.Set32(frame + 4, static_cast<u32>(b.d.size() - frame));
  return b.d;
}

std::vector<u8> MakeFile(const std::vector<std::vector<u8>>& screens) {
  Bytes b;
  b.U32(0x00465949);
  b.U32(0x40799A00);
  b.U32(0x18);
  for (int i = 0; i < 3; ++i) b.U32(0);
  // Two animations: the shape Box(0, 0, 640, 480) coming in from the left, and a group ending at -20, 80.
  const std::pair<u32, std::vector<std::pair<int, int>>> animations[] = {{kAnimation, Box(0, 0, 640, 480)},
                                                                         {kSlide, {{0, -20}, {1, 80}}}};
  b.U32(static_cast<u32>(std::size(animations)));
  for (const auto& [animation, box] : animations) {
    b.U16(0x50);
    b.U16(9);
    b.U32(static_cast<u32>(box.size()));
    b.U32(animation);
    b.U32(static_cast<u32>(16 + box.size() * 16));
    for (const auto& [channel, value] : box) {
      b.U16(0x51);
      b.U16(channel);
      b.U16(16);
      b.U16(2);
      b.U16(0);
      b.U16(value - 600);
      b.U16(8);
      b.U16(value);
    }
  }
  b.Set32(0x0C, static_cast<u32>(b.d.size()));
  const size_t block = b.d.size();
  b.U32(static_cast<u32>(screens.size()));
  for (size_t i = 0; i < screens.size() * 2; ++i) b.U32(0);
  for (size_t i = 0; i < screens.size(); ++i) {
    const auto packed = common::RefPackCompress(screens[i]);
    b.Set32(block + 4 + i * 8, u32{screens[i][0]} | (u32{screens[i][1]} << 8) | (u32{screens[i][2]} << 16) | (u32{screens[i][3]} << 24));
    b.Set32(block + 8 + i * 8, static_cast<u32>(b.d.size() - block));
    b.d.insert(b.d.end(), packed.begin(), packed.end());
    while (b.d.size() % 4) b.U8(0);
  }
  b.Set32(0x10, static_cast<u32>(b.d.size()));
  b.U32(0xAAAAAAAA);  // "textures"
  b.Set32(0x14, static_cast<u32>(b.d.size()));
  b.U32(0xBBBBBBBB);  // "fonts"
  return b.d;
}

u32 Get32(const std::vector<u8>& d, size_t at) {
  return u32{d[at]} | (u32{d[at + 1]} << 8) | (u32{d[at + 2]} << 16) | (u32{d[at + 3]} << 24);
}

std::vector<u8> ScreenOf(const std::vector<u8>& file, size_t index) {
  const size_t block = Get32(file, 0x0C);
  std::vector<u8> out;
  common::RefPackDecompress(std::span(file).subspan(block + Get32(file, block + 8 + index * 8)), out);
  return out;
}

std::map<u32, u32> Anchors(const std::vector<u8>& screen) {
  std::map<u32, u32> out;
  size_t at = Get32(screen, 4);
  const u32 count = Get32(screen, at);
  at += 4;
  for (u32 i = 0; i < count; ++i) {
    const u32 flags = Get32(screen, at + 8);
    CHECK((flags & 0x3FF) == kFlags);
    out[Get32(screen, at + 4)] = flags >> 10;
    at += screen[at + 2];
  }
  return out;
}

}  // namespace

SSX_TEST(RefPackRoundTrips) {
  std::mt19937 rng(7);
  for (const size_t size : {0, 1, 3, 4, 5, 113, 1500, 70000, 300000}) {
    for (int kind = 0; kind < 3; ++kind) {  // noise, few values, and repeats near and far
      std::vector<u8> data(size);
      for (size_t i = 0; i < size; ++i) {
        data[i] = static_cast<u8>(kind == 0 ? rng() : kind == 1 ? rng() % 3 : 0);
        if (kind == 2) data[i] = i >= 90000 ? data[i - 90000] : i >= 5000 && i % 9000 > 40 ? data[i - 5000] : static_cast<u8>(rng());
      }
      const std::vector<u8> packed = common::RefPackCompress(data);
      std::vector<u8> back;
      CHECK(common::RefPackDecompress(packed, back));
      CHECK(back == data);
      if (size >= 70000 && kind == 2) CHECK(packed.size() < size / 4);
      if (size > 4) CHECK(!common::RefPackDecompress(std::span(packed).first(packed.size() / 2), back));
    }
  }
}

SSX_TEST(Ssx3LuiAnchorsMenus) {
  using ssx3::LuiHash;
  CHECK(LuiHash("snowanim") != LuiHash("transition"));
  std::vector<u8> file = MakeFile({
      MakeScreen(LuiHash("snowanim"), {{kIcon, 1, {}, 0x02e8e267, {{0, -70}, {1, 10}, {6, 30}, {7, 30}}}}),
      MakeScreen(LuiHash("menu"),
                 {{kVector, 10, {}, 0, Box(0, 0, 640, 480)},
                  {kVector, 11, {}, 0, Box(451, -8, 652, 491)},                        // a fade against the right side
                  {kIcon, 12, {}, 0x74ae, {{0, -63}, {1, 101}, {6, 248}, {7, 218}, {9, 200}, {10, 200}}},
                  {kGroup, 13, {10, 11, 12}, 0, {{0, 0}, {1, 0}}},
                  {kVector, 14, {}, 0, Box(-5, 0, 460, 60)},                           // the frame's parts
                  {kVector, 23, {}, 0, Box(0, -300, 270, 60)},                         // with a panel behind a list
                  {kGroup, 0x0a7f2263, {14, 23}, 0, {{0, 0}, {1, 400}}},
                  {kText, 15, {}, 0, {{0, 65}, {1, 42}, {6, 300}, {7, 30}}},           // title
                  {kText, 16, {}, 0, {{0, 48}, {1, 400}, {6, 300}, {7, 30}}},          // help text
                  {kText, 17, {}, 0, {{0, 300}, {1, 200}, {6, 300}, {7, 30}}},         // a menu's entry
                  {kIcon, 0x0aba3a9f, {}, 5, {{0, 520}, {1, 26}, {6, 91}, {7, 43}}},
                  {kVector, 0x00acd7a5, {}, 0, Box(280, 55, 521, 57)},
                  {kVector, 18, {}, 0, Box(241, 137, 509, 157)},                       // the highlight
                  {kVector, 19, {}, 0, {}, kAnimation},
                  {kVector, 20, {}, 0, Box(-56, 160, 240, 182)},                       // a highlight from the left side
                  {kText, 21, {}, 0, {{0, 493}, {1, 397}, {6, 96}, {7, 40}}},          // loading progress
                  {kIcon, 22, {}, 5, {{0, 335}, {1, 209}, {6, 306}, {7, 271}}}}),      // a picture in the corner
      MakeScreen(LuiHash("PDATemplate"), {{kIcon, 0x0d5d60b4, {}, 5, {{0, 0}, {1, 450}, {6, 256}, {7, 30}}},  // the trim
                                          {kIcon, 0x0bd5d754, {}, 5, {{0, 256}, {1, 461}, {6, 127}, {7, 19}}},
                                          {kIcon, 0x05dc4a54, {}, 5, {{0, 383}, {1, 450}, {6, 256}, {7, 30}}}}),
      // A panel against the left side, in a group that slides in from a distance.
      MakeScreen(LuiHash("pause"), {{kVector, 30, {}, 0, Box(0, 0, 200, 290)}, {kGroup, 31, {30}, 0, {{0, -300}, {1, 80}}, kSlide}}),
  });
  const std::vector<u8> before = file;
  CHECK(ssx3::AnchorLui(file) == 18);

  CHECK(Anchors(ScreenOf(file, 0))[1] == 4);
  auto menu = Anchors(ScreenOf(file, 1));
  CHECK(menu[10] == 5 && menu[11] == 5 && menu[12] == 1 && menu[13] == 0);
  CHECK(menu[14] == 1 && menu[23] == 5 && menu[0x0a7f2263] == 0);
  CHECK(menu[15] == 1 && menu[16] == 1 && menu[17] == 0);
  CHECK(menu[0x0aba3a9f] == 2 && menu[0x00acd7a5] == 3 && menu[18] == 0);
  CHECK(menu[19] == 5);
  auto trim = Anchors(ScreenOf(file, 2));
  CHECK(trim[0x0d5d60b4] == 1 && trim[0x0bd5d754] == 3 && trim[0x05dc4a54] == 2);
  CHECK(Anchors(ScreenOf(file, 3))[30] == 5);
  CHECK(menu[20] == 5 && menu[21] == 2 && menu[22] == 2);
  // Nothing but the flags changed, and what follows the screens is still found.
  CHECK(ScreenOf(file, 1).size() == ScreenOf(before, 1).size());
  CHECK(Get32(file, Get32(file, 0x10)) == 0xAAAAAAAA && Get32(file, Get32(file, 0x14)) == 0xBBBBBBBB);
  // Doing it again changes nothing.
  std::vector<u8> again = file;
  CHECK(ssx3::AnchorLui(again) == 18);
  CHECK(again == file);
}

SSX_TEST(Ssx3LuiHidesOnline) {
  const u32 online = ssx3::LuiHash("5online");
  const std::vector<TestElement> elements = {{kText, 1, {}, 0, {{0, 300}, {1, 100}}},
                                             {kText, online, {}, 0, {{0, 300}, {1, 130}}},
                                             {kText, 3, {}, 0, {{0, 300}, {1, 160}}},
                                             {kMenu, 9, {1, online, 3}}};
  std::vector<u8> file = MakeFile({MakeScreen(ssx3::LuiHash("07main_men"), elements), MakeScreen(ssx3::LuiHash("other"), elements)});
  CHECK(ssx3::AnchorLui(file) >= 0);
  const auto at = [](const std::vector<u8>& screen, int element) {
    size_t at = Get32(screen, 4) + 4;
    while (element--) at += screen[at + 2];
    return at;
  };
  const std::vector<u8> menu = ScreenOf(file, 0), other = ScreenOf(file, 1);
  CHECK((Get32(menu, at(menu, 0) + 8) & 0x200) != 0);
  CHECK((Get32(menu, at(menu, 1) + 8) & 0x200) == 0);
  CHECK(menu[at(menu, 3) + 0x20] == 2);
  CHECK(Get32(menu, at(menu, 3) + 0x24) == 1 && Get32(menu, at(menu, 3) + 0x28) == 3);
  CHECK(other[at(other, 3) + 0x20] == 3 && (Get32(other, at(other, 1) + 8) & 0x200) != 0);  // only there
  const std::vector<u8> once = file;
  CHECK(ssx3::AnchorLui(file) >= 0 && file == once);
}

SSX_TEST(Ssx3LuiKeepsOnlySavingOnTheOptionsScreen) {
  const auto id = [](const char* name) { return ssx3::LuiHash(name); };
  std::vector<TestElement> elements;
  std::vector<u32> rows;
  for (int i = 0; i < 8; ++i) {
    rows.push_back(id(std::to_string(i + 1).c_str()));
    elements.push_back({kText, rows.back(), {}, 0, {{0, 300}, {1, 20 * i}}});
  }
  elements.push_back({kMenu, id("Menu"), rows, 0, {{0, 190}, {1, 110}}});
  elements.push_back({kVector, id("hl"), {}, 0, {{0, 186}, {1, 188}}});
  std::vector<u8> file = MakeFile({MakeScreen(id("18options"), elements), MakeScreen(id("other"), elements)});
  const std::vector<u8> before = ScreenOf(file, 0);
  CHECK(ssx3::AnchorLui(file) >= 0);
  const std::vector<u8> screen = ScreenOf(file, 0);
  size_t at = Get32(screen, 4) + 4;
  for (int i = 0; i < 8; ++i) {
    CHECK(((Get32(screen, at + 8) & 0x200) != 0) == (i >= 4));
    at += screen[at + 2];
  }
  CHECK(screen[at + 0x20] == 4);
  for (size_t i = 0; i < 4; ++i) CHECK(Get32(screen, at + 0x24 + i * 4) == rows[i + 4]);
  // The menu and the highlight go up by the four rows that are gone, and nothing else moves.
  std::vector<int> moved;
  for (size_t i = Get32(screen, 8); i + 1 < screen.size(); i += 2) {
    const auto y = [i](const std::vector<u8>& s) { return static_cast<i16>(s[i] | (s[i + 1] << 8)); };
    if (y(screen) != y(before)) moved.push_back(y(screen) - y(before));
  }
  CHECK(moved == std::vector<int>({-80, -80}));
  const std::vector<u8> other = ScreenOf(file, 1);
  CHECK(other[Get32(other, 4) + 4 + (at - Get32(screen, 4) - 4) + 0x20] == 8);
  const std::vector<u8> once = file;
  CHECK(ssx3::AnchorLui(file) >= 0 && file == once);
}

SSX_TEST(Ssx3LuiLeavesDamagedFilesAlone) {
  const std::vector<u8> good = MakeFile({MakeScreen(1, {{kVector, 10, {}, 0, Box(0, 0, 640, 480)}, {kGroup, 11, {10}, 0, {{0, 0}}}})});
  std::string error;
  for (size_t size = 0; size < good.size() - 8; size += 3) {
    std::vector<u8> cut(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size));
    const std::vector<u8> was = cut;
    CHECK(ssx3::AnchorLui(cut, &error) < 0);
    CHECK(cut == was);
  }
  // Any one byte wrong: never a crash or a hang, whatever it makes of it.
  for (size_t i = 0; i < good.size(); ++i) {
    for (const u8 v : {u8{0}, u8{0xFF}, u8{0x80}}) {
      std::vector<u8> bad = good;
      bad[i] = v;
      ssx3::AnchorLui(bad);
    }
  }
}
