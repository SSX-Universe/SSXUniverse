#pragma once

#include "ssx/core/types.h"

#include <vector>

namespace ssx::render {

// Simple shelf (row) rectangle packer for the glyph atlas. Rectangles are placed
// left to right on shelves; a new shelf opens when none of the existing ones fits.
class ShelfPacker {
public:
  ShelfPacker(u32 width, u32 height) : width_(width), height_(height) {}

  // Reserves a w x h rectangle. Returns false when the atlas is full.
  bool Pack(u32 w, u32 h, u32& outX, u32& outY) {
    if (w == 0 || h == 0 || w > width_ || h > height_) return false;

    Shelf* best = nullptr;
    for (Shelf& s : shelves_) {
      if (s.height >= h && width_ - s.cursorX >= w && (!best || s.height < best->height)) best = &s;
    }
    if (best) {
      outX = best->cursorX;
      outY = best->y;
      best->cursorX += w;
      return true;
    }

    const u32 shelfHeight = (h + 3u) & ~3u;  // round up to limit waste from slightly taller glyphs
    if (nextY_ + shelfHeight > height_) {
      if (nextY_ + h > height_) return false;
    }
    const u32 used = (nextY_ + shelfHeight > height_) ? h : shelfHeight;
    shelves_.push_back({nextY_, used, w});
    outX = 0;
    outY = nextY_;
    nextY_ += used;
    return true;
  }

  u32 Width() const { return width_; }
  u32 Height() const { return height_; }

private:
  struct Shelf {
    u32 y;
    u32 height;
    u32 cursorX;
  };

  u32 width_;
  u32 height_;
  u32 nextY_ = 0;
  std::vector<Shelf> shelves_;
};

}  // namespace ssx::render
