#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"

#include <deque>
#include <vector>

namespace ssx::launcher {

// A picture that is being painted on, with what was done to it, so that it can be undone. Its opacity is what the games
// keep other things in too (how much something shines), so painting leaves it as it is.
class PaintSheet {
public:
  static constexpr u32 kLongest = 4096;  // a side, as docs/plans/mod-format.md has it for mods' pictures
  // `original`: what the eraser brings back, of any size.
  PaintSheet(Image picture, Image original);

  const Image& Picture() const { return picture_; }

  struct Rgb {
    u8 r = 0, g = 0, b = 0;
    bool operator==(const Rgb&) const = default;
  };
  struct Brush {
    float width = 1.0f;    // pixels of the picture, up and down it
    float opacity = 1.0f;  // of the whole stroke: going over the same place again doesn't add to it
    bool erase = false;
    Rgb colour;
    float stretch = 1.0f;  // how much wider than high a pixel is shown: the brush is round there
  };
  // A stroke, as lines from where the last one ended. Places are in pixels of the picture, and may be outside it.
  void Begin(const Brush& brush);
  void Line(Vec2 from, Vec2 to);
  void End();
  bool Stroking() const { return stroking_; }

  // Everything that looks like the pixel at `at` and hangs together with it.
  void Fill(Vec2 at, Rgb colour, float opacity);
  // The colour there; false outside the picture.
  bool ColourAt(Vec2 at, Rgb& out) const;
  bool Replace(Image image);  // another picture in its place; false if there is nothing to it or it is too large
  bool CanEnlarge() const { return std::max(picture_.width, picture_.height) * 2 <= kLongest; }
  void Enlarge();  // to twice the size, for finer strokes

  bool CanUndo() const { return !undo_.empty() && !stroking_; }
  bool CanRedo() const { return !redo_.empty() && !stroking_; }
  void Undo();
  void Redo();

  // Whether it is another picture than when it was last saved, or opened.
  bool Changed() const { return state_ != saved_; }
  void Saved() { saved_ = state_, wasSaved_ = true; }
  bool WasSaved() const { return wasSaved_ && !Changed(); }  // since it was opened, and it is still as it was then

  struct Area {
    u32 x = 0, y = 0, width = 0, height = 0;
    bool Empty() const { return width == 0 || height == 0; }
  };
  // What of it changed since this was last asked. The size of the picture may have too: then it is all of it.
  Area TakeDirty();
  u32 Revision() const { return revision_; }  // goes up with every change

private:
  // How a part of the picture was, or with another size all of it.
  struct Step {
    Area area;
    Image pixels;
    bool whole = false;
    u32 state = 0;
  };
  static constexpr size_t kMostUndo = size_t{256} << 20;  // bytes of steps kept; the oldest are let go of first
  Step Taken(const Image& from, const Area& area) const;
  void Keep(Step step);
  void Swap(Step& step);
  void Touch(const Area& area);
  Area Everything() const { return {0, 0, picture_.width, picture_.height}; }
  void FitOriginal();

  Image picture_, original_, fitted_;  // fitted_: the original, as large as the picture is
  std::deque<Step> undo_, redo_;
  size_t undoBytes_ = 0;
  u32 state_ = 0, saved_ = 0, lastState_ = 0, revision_ = 0;
  bool wasSaved_ = false;
  Area dirty_;

  bool stroking_ = false;
  Brush brush_;
  Image before_;          // the stroke
  std::vector<u8> mask_;  // how much of each pixel it covers
  Area stroke_;
};

}  // namespace ssx::launcher
