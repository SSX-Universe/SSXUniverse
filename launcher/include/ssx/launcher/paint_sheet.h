#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"

#include <array>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace ssx::launcher {

// A picture that is being painted on, with what was done to it, so that it can be undone. Its opacity is what the games
// keep other things in too (how much something shines), so painting leaves it as it is. It is made of layers: the lowest
// is the background, which is all there is of an ordinary picture; those over it are see-through until they are painted on.
class PaintSheet {
public:
  static constexpr u32 kLongest = 4096;  // a side, as docs/plans/mod-format.md has it for mods' pictures
  // `original`: what the eraser brings back, of any size.
  PaintSheet(Image picture, Image original);

  const Image& Picture() const { return picture_; }  // with all of its layers

  struct Area {
    u32 x = 0, y = 0, width = 0, height = 0;
    bool Empty() const { return width == 0 || height == 0; }
  };
  // Where what is on a layer has been put, from where it was painted: moved, and about its own middle made larger or
  // smaller (less than nothing: the other way round) and turned.
  struct Placement {
    Vec2 move;                      // pixels of the picture
    float wide = 1.0f, high = 1.0f;
    float degrees = 0.0f;           // clockwise, after that
    float stretch = 1.0f;           // how much wider than high a pixel is shown: it is turned as it looks there
    bool operator==(const Placement& o) const { return move.x == o.move.x && move.y == o.move.y && wide == o.wide && high == o.high && degrees == o.degrees && stretch == o.stretch; }
  };

  struct Layer {
    std::shared_ptr<const Image> pixels;  // as large as the picture; its opacity is how much of it there is, but for the background's
    int number = 0;                       // which it was to be added; the background is 0
    bool shown = true;
    int opacity = 100;  // of a hundred
    // Until it is painted on, a layer that was put elsewhere has what it was before, so that putting it anywhere again starts
    // from that and it doesn't get worse every time.
    std::shared_ptr<const Image> source = {};
    Area content = {};  // the part of that with something on it
    Placement placed = {};
  };
  int LayerCount() const { return static_cast<int>(layers_.size()); }
  const Layer& LayerAt(int index) const { return layers_[static_cast<size_t>(index)]; }  // from the lowest
  int Active() const { return active_; }  // the one that is painted on
  void SetActive(int index);
  void AddLayer();                        // over the one that is active, which it is then
  bool CanRemove() const { return active_ > 0 && !stroking_; }
  void RemoveLayer();
  bool CanMove(int by) const { return active_ > 0 && active_ + by > 0 && active_ + by < LayerCount() && !stroking_; }
  void MoveLayer(int by);
  bool CanMerge() const { return active_ > 0 && layers_[static_cast<size_t>(active_)].shown && layers_[static_cast<size_t>(active_) - 1].shown && !stroking_; }
  void MergeDown();                       // into the one under it; it looks the same
  void SetShown(int index, bool shown);   // the background always is
  void SetOpacity(int index, int percent);
  // What of the active layer has something on it, before it was placed; empty for the background, which stays where it is.
  Area Content(float stretch);
  Placement Placed(float stretch) const;
  // Steps with the same `gesture`, one after the other, are undone at once.
  void Place(const Placement& to, int gesture);
  static std::array<Vec2, 4> Corners(const Area& content, const Placement& placed);  // from the upper left one, clockwise
  // The layers this picture was saved with. False, and nothing changes, unless together they are the very picture it is.
  bool Restore(std::vector<Layer> layers);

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
    bool blend = false;    // runs the colours that are on the layer into each other instead, most in its middle
  };
  // A stroke, as lines from where the last one ended. Places are in pixels of the picture, and may be outside it.
  void Begin(const Brush& brush);
  void Line(Vec2 from, Vec2 to);
  void End();
  bool Stroking() const { return stroking_; }

  // Everything that looks like the pixel at `at` and hangs together with it, whichever layers that is from.
  void Fill(Vec2 at, Rgb colour, float opacity);
  // The colour there; false outside the picture.
  bool ColourAt(Vec2 at, Rgb& out) const;
  // Another picture in place of the active layer; false if there is nothing to it or it is too large. The background may
  // be of another size, which the others then get too; on another layer it goes in the middle, as large as there is room.
  bool Replace(Image image);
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

  // What of it changed since this was last asked. The size of the picture may have too: then it is all of it.
  Area TakeDirty();
  u32 Revision() const { return revision_; }  // goes up with every change

private:
  // How a part of a layer was, or which layers there were.
  struct Step {
    int layer = 0;
    Area area;
    Image pixels;
    std::optional<std::vector<Layer>> layers = {};
    int active = 0;
    u32 state = 0;
    size_t bytes = 0;
  };
  static constexpr size_t kMostUndo = size_t{256} << 20;  // bytes of steps kept; the oldest are let go of first
  Step Taken(const Image& from, const Area& area) const;
  void KeepLayers(bool resized = false);
  Image& Paintable();  // the active layer's pixels, which no step has any more
  void Compose(const Area& area);
  void ComposeAll();
  void Keep(Step step);
  void Swap(Step& step);
  void Touch(const Area& area);
  Area Everything() const { return {0, 0, picture_.width, picture_.height}; }
  void FitOriginal();

  Image picture_, original_, fitted_;  // fitted_: the original, as large as the picture is
  std::vector<Layer> layers_;
  int active_ = 0, lastNumber_ = 0;
  int fading_ = -1;  // the layer whose opacity the last step changed: more of that is the same step
  int placing_ = 0;  // the gesture the last step was, if it placed a layer
  bool StartsFrom(float stretch) const;  // whether the active layer's source is what it is placed from
  const Image* contentOf_ = nullptr;     // what Content last looked at
  u32 contentRevision_ = 0;
  Area content_;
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
