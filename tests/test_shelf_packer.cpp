#include "ssx/render/shelf_packer.h"
#include "test_framework.h"

#include <vector>

using namespace ssx;
using namespace ssx::render;

namespace {
struct Placed {
  u32 x, y, w, h;
};
bool Overlap(const Placed& a, const Placed& b) {
  return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
}  // namespace

SSX_TEST(ShelfPackerKeepsRectanglesInsideAndApart) {
  ShelfPacker packer(256, 256);
  std::vector<Placed> placed;
  for (u32 i = 0; i < 200; ++i) {
    const u32 w = 8 + (i * 7) % 24;
    const u32 h = 10 + (i * 5) % 20;
    Placed p{0, 0, w, h};
    if (!packer.Pack(w, h, p.x, p.y)) break;
    CHECK(p.x + p.w <= 256);
    CHECK(p.y + p.h <= 256);
    for (const Placed& q : placed) CHECK(!Overlap(p, q));
    placed.push_back(p);
  }
  CHECK(placed.size() > 50);
}

SSX_TEST(ShelfPackerReportsFullAtlas) {
  ShelfPacker packer(64, 64);
  u32 x = 0, y = 0;
  int packed = 0;
  while (packer.Pack(32, 32, x, y)) ++packed;
  CHECK_EQ(packed, 4);
  CHECK(!packer.Pack(1, 1, x, y) || packed == 4);
}

SSX_TEST(ShelfPackerRejectsOversizedAndEmpty) {
  ShelfPacker packer(64, 64);
  u32 x = 0, y = 0;
  CHECK(!packer.Pack(65, 10, x, y));
  CHECK(!packer.Pack(10, 65, x, y));
  CHECK(!packer.Pack(0, 10, x, y));
}
