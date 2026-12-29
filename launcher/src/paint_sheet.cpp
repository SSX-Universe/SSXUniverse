#include "ssx/launcher/paint_sheet.h"

#include "ssx/core/packed_image.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace ssx::launcher {
namespace {

constexpr int kAlike = 20;  // how far a channel may be from the one that was pressed for Fill to go on

PaintSheet::Area Both(const PaintSheet::Area& a, const PaintSheet::Area& b) {
  if (a.Empty()) return b;
  if (b.Empty()) return a;
  const u32 x = std::min(a.x, b.x), y = std::min(a.y, b.y);
  return {x, y, std::max(a.x + a.width, b.x + b.width) - x, std::max(a.y + a.height, b.y + b.height) - y};
}

u8 Mixed(u8 from, u8 to, float t) { return static_cast<u8>(std::lerp(static_cast<float>(from), static_cast<float>(to), t) + 0.5f); }

// `colour` over the pixel `p`, which may be see-through itself.
void Over(u8* p, const u8* colour, float much) {
  const float under = static_cast<float>(p[3]) / 255.0f * (1.0f - much), all = much + under;
  if (all <= 0.0f) return;
  for (size_t c = 0; c < 3; ++c) p[c] = static_cast<u8>((static_cast<float>(colour[c]) * much + static_cast<float>(p[c]) * under) / all + 0.5f);
  p[3] = static_cast<u8>(all * 255.0f + 0.5f);
}

// To another size. Where a layer is see-through its colour means nothing, so it mustn't get into what is beside it.
Image Resized(const Image& from, u32 width, u32 height, bool background) {
  if (background) return Scaled(from, width, height);
  Image colours = from;
  for (size_t i = 0; i < colours.rgba.size(); i += 4) {
    for (size_t c = 0; c < 3; ++c) colours.rgba[i + c] = static_cast<u8>((u32{colours.rgba[i + c]} * colours.rgba[i + 3] + 127u) / 255u);
  }
  Image out = Scaled(colours, width, height);
  for (size_t i = 0; i < out.rgba.size(); i += 4) {
    for (size_t c = 0; out.rgba[i + 3] > 0 && c < 3; ++c) out.rgba[i + c] = static_cast<u8>(std::min(255u, (u32{out.rgba[i + c]} * 255u + out.rgba[i + 3] / 2u) / out.rgba[i + 3]));
  }
  return out;
}

// From a place on the layer as it was to where that is now: to = middle + (a b; c d) * (from - centre).
struct Way {
  Vec2 centre, middle;
  float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f;
  Vec2 To(Vec2 p) const { return {middle.x + a * (p.x - centre.x) + b * (p.y - centre.y), middle.y + c * (p.x - centre.x) + d * (p.y - centre.y)}; }
};

Way WayOf(const PaintSheet::Area& content, const PaintSheet::Placement& placed) {
  const float stretch = std::clamp(placed.stretch, 0.01f, 100.0f);
  const int quarters = static_cast<int>(std::lround(placed.degrees / 90.0f));
  const bool straight = placed.degrees == static_cast<float>(quarters) * 90.0f;
  constexpr float kCos[] = {1, 0, -1, 0}, kSin[] = {0, 1, 0, -1};  // exactly
  const float angle = placed.degrees * 3.14159265f / 180.0f, cos = straight ? kCos[quarters & 3] : std::cos(angle), sin = straight ? kSin[quarters & 3] : std::sin(angle);
  Way way;
  way.centre = {static_cast<float>(content.x) + static_cast<float>(content.width) * 0.5f, static_cast<float>(content.y) + static_cast<float>(content.height) * 0.5f};
  way.middle = {way.centre.x + placed.move.x, way.centre.y + placed.move.y};
  way.a = cos * placed.wide, way.b = -sin * placed.high / stretch;
  way.c = sin * placed.wide * stretch, way.d = cos * placed.high;
  if (straight) {  // its edges are where pixels begin, or all of it would be blurred
    const Vec2 half((std::abs(way.a) * static_cast<float>(content.width) + std::abs(way.b) * static_cast<float>(content.height)) * 0.5f, (std::abs(way.c) * static_cast<float>(content.width) + std::abs(way.d) * static_cast<float>(content.height)) * 0.5f);
    way.middle = {std::round(way.middle.x - half.x) + half.x, std::round(way.middle.y - half.y) + half.y};
  }
  return way;
}

// The pixels of a picture of that size which it is on, and those beside its edges.
PaintSheet::Area Reach(const PaintSheet::Area& content, const PaintSheet::Placement& placed, u32 width, u32 height) {
  const std::array<Vec2, 4> corners = PaintSheet::Corners(content, placed);
  Vec2 low = corners[0], high = corners[0];
  for (const Vec2& p : corners) low = {std::min(low.x, p.x), std::min(low.y, p.y)}, high = {std::max(high.x, p.x), std::max(high.y, p.y)};
  const auto within = [](float v, u32 of) { return static_cast<u32>(std::clamp(v, 0.0f, static_cast<float>(of))); };
  const u32 x = within(std::floor(low.x) - 1.0f, width), y = within(std::floor(low.y) - 1.0f, height);
  return {x, y, within(std::ceil(high.x) + 1.0f, width) - x, within(std::ceil(high.y) + 1.0f, height) - y};
}

void DrawPlaced(const Image& source, const PaintSheet::Area& content, const PaintSheet::Placement& placed, Image& out) {
  const Way way = WayOf(content, placed);
  const float all = way.a * way.d - way.b * way.c;
  if (std::abs(all) < 1e-9f) return;
  const float a = way.d / all, b = -way.b / all, c = -way.c / all, d = way.a / all;  // the way back
  // Smaller than it was, a pixel shows several of its own: it looks at as many places.
  const int places = std::clamp(static_cast<int>(std::ceil(std::max(std::hypot(a, c), std::hypot(b, d)) - 0.01f)), 1, 8);
  const float each = 1.0f / static_cast<float>(places), share = each * each;
  const int left = static_cast<int>(content.x), top = static_cast<int>(content.y), right = left + static_cast<int>(content.width), bottom = top + static_cast<int>(content.height);
  const PaintSheet::Area area = Reach(content, placed, out.width, out.height);
  for (u32 y = area.y; y < area.y + area.height; ++y) {
    for (u32 x = area.x; x < area.x + area.width; ++x) {
      float sum[4] = {};  // colours as much as there is of them
      for (int i = 0; i < places * places; ++i) {
        const Vec2 p(static_cast<float>(x) + (static_cast<float>(i % places) + 0.5f) * each - way.middle.x, static_cast<float>(y) + (static_cast<float>(i / places) + 0.5f) * each - way.middle.y);
        const float u = way.centre.x + a * p.x + b * p.y - 0.5f, v = way.centre.y + c * p.x + d * p.y - 0.5f;
        const float fu = std::floor(u), fv = std::floor(v);
        if (fu < static_cast<float>(left - 1) || fv < static_cast<float>(top - 1) || fu >= static_cast<float>(right) || fv >= static_cast<float>(bottom)) continue;
        const int iu = static_cast<int>(fu), iv = static_cast<int>(fv);
        for (int n = 0; n < 4; ++n) {
          const int sx = iu + (n & 1), sy = iv + (n >> 1);
          const float much = ((n & 1) ? u - fu : 1.0f - (u - fu)) * ((n >> 1) ? v - fv : 1.0f - (v - fv)) * share;
          if (much <= 0.0f || sx < left || sy < top || sx >= right || sy >= bottom) continue;
          const u8* from = &source.rgba[(static_cast<size_t>(sy) * source.width + static_cast<size_t>(sx)) * 4];
          const float there = much * static_cast<float>(from[3]);
          for (size_t k = 0; k < 3; ++k) sum[k] += there * static_cast<float>(from[k]);
          sum[3] += there;
        }
      }
      if (sum[3] < 0.5f) continue;
      u8* to = &out.rgba[(size_t{y} * out.width + x) * 4];
      for (size_t k = 0; k < 3; ++k) to[k] = static_cast<u8>(std::min(sum[k] / sum[3] + 0.5f, 255.0f));
      to[3] = static_cast<u8>(std::min(sum[3] + 0.5f, 255.0f));
    }
  }
}

// What is around each place of `area`, on the whole, up to twice that many pixels away: colours as much as there is of them, and
// how much there is. `solid`: all of it counts, whatever its opacity.
std::vector<float> Around(const Image& from, const PaintSheet::Area& area, int across, int down, bool solid) {
  const int left = std::max(static_cast<int>(area.x) - 2 * across, 0), right = std::min(static_cast<int>(area.x + area.width) + 2 * across, static_cast<int>(from.width));
  const int top = std::max(static_cast<int>(area.y) - 2 * down, 0), bottom = std::min(static_cast<int>(area.y + area.height) + 2 * down, static_cast<int>(from.height));
  const size_t w = static_cast<size_t>(right - left), h = static_cast<size_t>(bottom - top);
  std::vector<float> all(w * h * 4), line(std::max(w, h) * 4);
  for (size_t y = 0; y < h; ++y) {
    for (size_t x = 0; x < w; ++x) {
      const u8* p = &from.rgba[((static_cast<size_t>(top) + y) * from.width + static_cast<size_t>(left) + x) * 4];
      const float much = solid ? 1.0f : static_cast<float>(p[3]) / 255.0f;
      for (size_t c = 0; c < 3; ++c) all[(y * w + x) * 4 + c] = static_cast<float>(p[c]) * much;
      all[(y * w + x) * 4 + 3] = much;
    }
  }
  // Twice the middle of those beside it, one way and then the other, which comes out nearly round.
  const auto even = [&](float* first, size_t step, size_t count, int reach) {
    for (size_t i = 0; i < count; ++i) std::copy_n(first + i * step, 4, &line[i * 4]);
    double sum[4] = {};
    size_t begin = 0, end = 0;
    for (size_t i = 0; i < count; ++i) {
      for (; end < std::min(i + static_cast<size_t>(reach) + 1, count); ++end) for (size_t c = 0; c < 4; ++c) sum[c] += line[end * 4 + c];
      for (; begin + static_cast<size_t>(reach) < i; ++begin) for (size_t c = 0; c < 4; ++c) sum[c] -= line[begin * 4 + c];
      for (size_t c = 0; c < 4; ++c) first[i * step + c] = static_cast<float>(std::max(sum[c], 0.0) / static_cast<double>(end - begin));
    }
  };
  for (int pass = 0; pass < 2; ++pass) {
    for (size_t y = 0; y < h; ++y) even(&all[y * w * 4], 4, w, across);
    for (size_t x = 0; x < w; ++x) even(&all[x * 4], w * 4, h, down);
  }
  std::vector<float> out(size_t{area.width} * area.height * 4);
  for (u32 y = 0; y < area.height; ++y) {
    std::copy_n(&all[((area.y + y - static_cast<size_t>(top)) * w + area.x - static_cast<size_t>(left)) * 4], size_t{area.width} * 4, &out[size_t{y} * area.width * 4]);
  }
  return out;
}

}  // namespace

std::array<Vec2, 4> PaintSheet::Corners(const Area& content, const Placement& placed) {
  const Way way = WayOf(content, placed);
  const float x = static_cast<float>(content.x), y = static_cast<float>(content.y), w = static_cast<float>(content.width), h = static_cast<float>(content.height);
  return {way.To({x, y}), way.To({x + w, y}), way.To({x + w, y + h}), way.To({x, y + h})};
}

PaintSheet::PaintSheet(Image picture, Image original) : picture_(std::move(picture)), original_(std::move(original)) {
  layers_.push_back({.pixels = std::make_shared<Image>(picture_)});
  FitOriginal();
  dirty_ = Everything();
}

void PaintSheet::FitOriginal() { fitted_ = Scaled(original_.Empty() ? picture_ : original_, picture_.width, picture_.height); }

void PaintSheet::Touch(const Area& area) {
  dirty_ = Both(dirty_, area);
  ++revision_;
}

PaintSheet::Area PaintSheet::TakeDirty() { return std::exchange(dirty_, {}); }

// The part of the picture that the layers make there.
void PaintSheet::Compose(const Area& area) {
  const u32 w = picture_.width;
  for (u32 y = area.y; y < area.y + area.height; ++y) {
    const size_t start = (size_t{y} * w + area.x) * 4;
    std::memcpy(&picture_.rgba[start], &layers_.front().pixels->rgba[start], size_t{area.width} * 4);
    for (size_t l = 1; l < layers_.size(); ++l) {
      const Layer& layer = layers_[l];
      if (!layer.shown || layer.opacity <= 0) continue;
      const u8* from = &layer.pixels->rgba[start];
      u8* to = &picture_.rgba[start];
      for (u32 x = 0; x < area.width; ++x, from += 4, to += 4) {
        if (from[3] == 0) continue;
        const float much = static_cast<float>(from[3]) / 255.0f * static_cast<float>(layer.opacity) / 100.0f;
        for (size_t c = 0; c < 3; ++c) to[c] = Mixed(to[c], from[c], much);
      }
    }
  }
}

void PaintSheet::ComposeAll() {
  const Image& lowest = *layers_.front().pixels;
  const bool resized = lowest.width != picture_.width || lowest.height != picture_.height;
  if (resized) picture_ = lowest, FitOriginal(), dirty_ = {};
  Compose(Everything());
  Touch(Everything());
}

Image& PaintSheet::Paintable() {
  Layer& layer = layers_[static_cast<size_t>(active_)];
  layer.source.reset();
  std::shared_ptr<const Image>& pixels = layer.pixels;
  if (pixels.use_count() > 1) pixels = std::make_shared<Image>(*pixels);
  return const_cast<Image&>(*pixels);  // made here, never const itself
}

// Before the layers themselves are changed. They share their pixels with the step until those are painted on.
void PaintSheet::KeepLayers(bool resized) {
  const size_t one = size_t{picture_.width} * picture_.height * 4;
  Keep({.layers = layers_, .active = active_, .state = state_, .bytes = resized ? one * layers_.size() : one});
}

void PaintSheet::SetActive(int index) {
  if (!stroking_) active_ = std::clamp(index, 0, LayerCount() - 1), placing_ = 0;
}

// Turned as it looks with other pixels, it would change its shape if it were turned from there on.
bool PaintSheet::StartsFrom(float stretch) const {
  const Layer& layer = layers_[static_cast<size_t>(active_)];
  return layer.source && (layer.placed.stretch == stretch || layer.placed.degrees == 0.0f);
}

PaintSheet::Placement PaintSheet::Placed(float stretch) const {
  Placement placed = StartsFrom(stretch) ? layers_[static_cast<size_t>(active_)].placed : Placement{};
  placed.stretch = stretch;
  return placed;
}

PaintSheet::Area PaintSheet::Content(float stretch) {
  if (active_ == 0) return {};
  const Layer& layer = layers_[static_cast<size_t>(active_)];
  if (StartsFrom(stretch)) return layer.content;
  if (contentOf_ == layer.pixels.get() && contentRevision_ == revision_) return content_;
  contentOf_ = layer.pixels.get(), contentRevision_ = revision_, content_ = {};
  const Image& pixels = *layer.pixels;
  for (u32 y = 0; y < pixels.height; ++y) {
    const u8* row = &pixels.rgba[size_t{y} * pixels.width * 4];
    u32 first = 0, end = pixels.width;
    while (first < end && row[first * 4 + 3] == 0) ++first;
    while (end > first && row[(end - 1) * 4 + 3] == 0) --end;
    if (first < end) content_ = Both(content_, {first, y, end - first, 1});
  }
  return content_;
}

void PaintSheet::Place(const Placement& to, int gesture) {
  const Placement now = Placed(to.stretch);
  const Area content = Content(to.stretch);
  if (stroking_ || content.Empty() || to == now) return;
  if (placing_ != gesture) KeepLayers();
  else state_ = ++lastState_;
  placing_ = gesture;
  Layer& layer = layers_[static_cast<size_t>(active_)];
  if (!StartsFrom(to.stretch)) layer.source = layer.pixels, layer.content = content;
  layer.placed = to;
  if (to == Placement{.stretch = to.stretch}) {
    layer.pixels = layer.source;
  } else {
    auto pixels = std::make_shared<Image>(Image{picture_.width, picture_.height, {}});
    pixels->rgba.resize(size_t{picture_.width} * picture_.height * 4);
    DrawPlaced(*layer.source, content, to, *pixels);
    layer.pixels = std::move(pixels);
  }
  const Area area = Both(Reach(content, now, picture_.width, picture_.height), Reach(content, to, picture_.width, picture_.height));
  if (area.Empty()) return;
  Compose(area);
  Touch(area);
}

void PaintSheet::AddLayer() {
  if (stroking_) return;
  KeepLayers();
  auto pixels = std::make_shared<Image>(Image{picture_.width, picture_.height, {}});
  pixels->rgba.resize(size_t{picture_.width} * picture_.height * 4);
  layers_.insert(layers_.begin() + ++active_, {.pixels = std::move(pixels), .number = ++lastNumber_});
}

void PaintSheet::RemoveLayer() {
  if (!CanRemove()) return;
  KeepLayers();
  layers_.erase(layers_.begin() + active_--);
  ComposeAll();
}

void PaintSheet::MoveLayer(int by) {
  if (!CanMove(by)) return;
  KeepLayers();
  std::swap(layers_[static_cast<size_t>(active_)], layers_[static_cast<size_t>(active_ + by)]);
  active_ += by;
  ComposeAll();
}

void PaintSheet::MergeDown() {
  if (!CanMerge()) return;
  KeepLayers();
  const Layer over = layers_[static_cast<size_t>(active_)];
  layers_.erase(layers_.begin() + active_--);
  Layer& under = layers_[static_cast<size_t>(active_)];
  Image& to = Paintable();
  for (size_t i = 0; i < to.rgba.size(); i += 4) {
    if (active_ > 0 && under.opacity < 100) to.rgba[i + 3] = static_cast<u8>((to.rgba[i + 3] * under.opacity + 50) / 100);
    const u8* from = &over.pixels->rgba[i];
    const float much = static_cast<float>(from[3]) / 255.0f * static_cast<float>(over.opacity) / 100.0f;
    if (much <= 0.0f) continue;
    if (active_ > 0) Over(&to.rgba[i], from, much);
    else for (size_t c = 0; c < 3; ++c) to.rgba[i + c] = Mixed(to.rgba[i + c], from[c], much);
  }
  under.opacity = 100;
  ComposeAll();
}

void PaintSheet::SetShown(int index, bool shown) {
  if (stroking_ || index <= 0 || index >= LayerCount() || LayerAt(index).shown == shown) return;
  KeepLayers();
  layers_[static_cast<size_t>(index)].shown = shown;
  ComposeAll();
}

void PaintSheet::SetOpacity(int index, int percent) {
  percent = std::clamp(percent, 0, 100);
  if (stroking_ || index <= 0 || index >= LayerCount() || LayerAt(index).opacity == percent) return;
  if (fading_ != index) KeepLayers();
  else state_ = ++lastState_;
  fading_ = index;
  layers_[static_cast<size_t>(index)].opacity = percent;
  ComposeAll();
}

bool PaintSheet::Restore(std::vector<Layer> layers) {
  if (layers.size() < 2 || stroking_) return false;
  int last = 0;
  for (Layer& layer : layers) {
    if (!layer.pixels || layer.pixels->width != picture_.width || layer.pixels->height != picture_.height || layer.pixels->rgba.size() != picture_.rgba.size()) return false;
    layer.opacity = std::clamp(layer.opacity, 0, 100);
    last = std::max(last, layer.number);
  }
  layers.front().number = 0, layers.front().shown = true, layers.front().opacity = 100;
  const Image now = picture_;
  std::swap(layers_, layers);
  Compose(Everything());
  if (picture_.rgba != now.rgba) return std::swap(layers_, layers), picture_ = now, false;
  lastNumber_ = last;
  active_ = LayerCount() - 1;
  return true;
}

PaintSheet::Step PaintSheet::Taken(const Image& from, const Area& area) const {
  Step step{.layer = active_, .area = area, .pixels = {area.width, area.height, {}}, .state = state_, .bytes = size_t{area.width} * area.height * 4};
  step.pixels.rgba.resize(size_t{area.width} * area.height * 4);
  for (u32 y = 0; y < area.height; ++y) std::memcpy(&step.pixels.rgba[size_t{y} * area.width * 4], &from.rgba[(size_t{area.y + y} * from.width + area.x) * 4], size_t{area.width} * 4);
  return step;
}

void PaintSheet::Keep(Step step) {
  redo_.clear();
  fading_ = -1, placing_ = 0;
  undoBytes_ += step.bytes;
  undo_.push_back(std::move(step));
  while (undo_.size() > 1 && undoBytes_ > kMostUndo) undoBytes_ -= undo_.front().bytes, undo_.pop_front();
  state_ = ++lastState_;
}

void PaintSheet::Swap(Step& step) {
  fading_ = -1, placing_ = 0;
  std::swap(step.state, state_);
  if (step.layers) {
    std::swap(*step.layers, layers_);
    std::swap(step.active, active_);
    ComposeAll();
    return;
  }
  active_ = step.layer;
  Image& picture = Paintable();
  for (u32 y = 0; y < step.area.height; ++y) {
    const auto row = step.pixels.rgba.begin() + static_cast<std::ptrdiff_t>(size_t{y} * step.area.width * 4);
    std::swap_ranges(row, row + static_cast<std::ptrdiff_t>(size_t{step.area.width} * 4), picture.rgba.begin() + static_cast<std::ptrdiff_t>((size_t{step.area.y + y} * picture.width + step.area.x) * 4));
  }
  Compose(step.area);
  Touch(step.area);
}

void PaintSheet::Undo() {
  if (!CanUndo()) return;
  Step step = std::move(undo_.back());
  undo_.pop_back();
  undoBytes_ -= step.bytes;
  Swap(step);
  redo_.push_back(std::move(step));
}

void PaintSheet::Redo() {
  if (!CanRedo()) return;
  Step step = std::move(redo_.back());
  redo_.pop_back();
  Swap(step);
  undoBytes_ += step.bytes;
  undo_.push_back(std::move(step));
}

void PaintSheet::Begin(const Brush& brush) {
  if (stroking_) End();
  stroking_ = true;
  brush_ = brush;
  before_ = *layers_[static_cast<size_t>(active_)].pixels;
  Paintable();
  mask_.assign(size_t{picture_.width} * picture_.height, 0);
  stroke_ = {};
}

void PaintSheet::Line(Vec2 from, Vec2 to) {
  if (!stroking_) return;
  const float radius = std::max(brush_.width, 1.0f) * 0.5f, stretch = std::clamp(brush_.stretch, 0.01f, 100.0f);
  const auto low = [&](float a, float b, float reach, u32 of) { return static_cast<u32>(std::clamp(std::floor(std::min(a, b) - reach), 0.0f, static_cast<float>(of))); };
  const auto high = [&](float a, float b, float reach, u32 of) { return static_cast<u32>(std::clamp(std::ceil(std::max(a, b) + reach), 0.0f, static_cast<float>(of))); };
  const float across = radius / stretch + 1.0f, down = radius + 1.0f;
  const u32 left = low(from.x, to.x, across, picture_.width), right = high(from.x, to.x, across, picture_.width), top = low(from.y, to.y, down, picture_.height), bottom = high(from.y, to.y, down, picture_.height);
  if (left >= right || top >= bottom) return;
  const Vec2 along((to.x - from.x) * stretch, to.y - from.y);  // in heights of a pixel, both ways
  const float length = along.x * along.x + along.y * along.y;
  constexpr float kReach = 0.7f;  // of the brush: how far colours run into each other
  bool any = false;
  Image& layer = Paintable();
  std::vector<float> around;  // as it was before the stroke, so that it doesn't matter how that is cut into lines
  if (brush_.blend) around = Around(before_, {left, top, right - left, bottom - top}, std::max(static_cast<int>(radius * kReach / stretch), 1), std::max(static_cast<int>(radius * kReach), 1), active_ == 0);
  for (u32 y = top; y < bottom; ++y) {
    for (u32 x = left; x < right; ++x) {
      const Vec2 p((static_cast<float>(x) + 0.5f - from.x) * stretch, static_cast<float>(y) + 0.5f - from.y);
      const float t = length > 0.0f ? std::clamp((p.x * along.x + p.y * along.y) / length, 0.0f, 1.0f) : 0.0f;
      const float away = std::hypot(p.x - along.x * t, p.y - along.y * t);
      float covers = std::clamp(radius + 0.5f - away, 0.0f, 1.0f);
      if (brush_.blend) covers *= 1.0f - std::pow(std::min(away / (radius + 0.5f), 1.0f), 3.0f);  // no edge of its own
      const size_t i = size_t{y} * picture_.width + x;
      const u8 mask = static_cast<u8>(covers * 255.0f + 0.5f);
      if (mask <= mask_[i]) continue;
      mask_[i] = mask, any = true;
      const float much = static_cast<float>(mask) / 255.0f * std::clamp(brush_.opacity, 0.0f, 1.0f);
      const u8 colour[3] = {brush_.colour.r, brush_.colour.g, brush_.colour.b};
      u8* to = &layer.rgba[i * 4];
      const u8* was = &before_.rgba[i * 4];
      if (brush_.blend) {
        const float* beside = &around[(size_t{y - top} * (right - left) + (x - left)) * 4];
        const float own = active_ == 0 ? 1.0f : static_cast<float>(was[3]) / 255.0f, there = std::lerp(own, beside[3], much);
        for (size_t c = 0; c < 3 && there > 0.0f; ++c) to[c] = static_cast<u8>(std::clamp(std::lerp(static_cast<float>(was[c]) * own, beside[c], much) / there + 0.5f, 0.0f, 255.0f));
        if (active_ > 0) to[3] = static_cast<u8>(std::clamp(there * 255.0f + 0.5f, 0.0f, 255.0f));
      } else if (active_ == 0) {
        for (size_t c = 0; c < (brush_.erase ? 4u : 3u); ++c) to[c] = Mixed(was[c], brush_.erase ? fitted_.rgba[i * 4 + c] : colour[c], much);
      } else if (brush_.erase) {
        to[3] = Mixed(was[3], 0, much);
      } else {
        std::memcpy(to, was, 4);
        Over(to, colour, much);
      }
    }
  }
  if (!any) return;
  const Area area{left, top, right - left, bottom - top};
  stroke_ = Both(stroke_, area);
  Compose(area);
  Touch(area);
}

void PaintSheet::End() {
  if (!std::exchange(stroking_, false)) return;
  if (!stroke_.Empty()) Keep(Taken(before_, stroke_));
  before_ = {}, mask_ = {};
}

bool PaintSheet::ColourAt(Vec2 at, Rgb& out) const {
  if (at.x < 0.0f || at.y < 0.0f || at.x >= static_cast<float>(picture_.width) || at.y >= static_cast<float>(picture_.height)) return false;
  const u8* p = &picture_.rgba[(size_t{static_cast<u32>(at.y)} * picture_.width + static_cast<u32>(at.x)) * 4];
  out = {p[0], p[1], p[2]};
  return true;
}

void PaintSheet::Fill(Vec2 at, Rgb colour, float opacity) {
  Rgb from;
  if (stroking_ || !ColourAt(at, from)) return;
  const u32 w = picture_.width, h = picture_.height;
  const auto alike = [&](size_t i) {
    const u8* p = &picture_.rgba[i * 4];
    return std::abs(p[0] - from.r) <= kAlike && std::abs(p[1] - from.g) <= kAlike && std::abs(p[2] - from.b) <= kAlike;
  };
  std::vector<u8> found(size_t{w} * h, 0);
  std::vector<u32> open{static_cast<u32>(at.y) * w + static_cast<u32>(at.x)};
  found[open.front()] = 1;
  Area area{open.front() % w, open.front() / w, 1, 1};
  while (!open.empty()) {
    const u32 i = open.back(), x = i % w, y = i / w;
    open.pop_back();
    area = Both(area, {x, y, 1, 1});
    const auto look = [&](u32 n) {
      if (!found[n] && alike(n)) found[n] = 1, open.push_back(n);
    };
    if (x > 0) look(i - 1);
    if (x + 1 < w) look(i + 1);
    if (y > 0) look(i - w);
    if (y + 1 < h) look(i + w);
  }
  Image& layer = Paintable();
  Keep(Taken(layer, area));
  const u8 to[3] = {colour.r, colour.g, colour.b};
  for (u32 y = area.y; y < area.y + area.height; ++y) {
    for (u32 x = area.x; x < area.x + area.width; ++x) {
      const size_t i = size_t{y} * w + x;
      if (!found[i]) continue;
      u8* p = &layer.rgba[i * 4];
      if (active_ > 0) Over(p, to, std::clamp(opacity, 0.0f, 1.0f));
      else for (size_t c = 0; c < 3; ++c) p[c] = Mixed(p[c], to[c], std::clamp(opacity, 0.0f, 1.0f));
    }
  }
  Compose(area);
  Touch(area);
}

bool PaintSheet::Replace(Image image) {
  if (image.Empty() || std::max(image.width, image.height) > kLongest || image.rgba.size() != size_t{image.width} * image.height * 4) return false;
  End();
  if (active_ > 0) {
    const float fits = std::min(static_cast<float>(picture_.width) / static_cast<float>(image.width), static_cast<float>(picture_.height) / static_cast<float>(image.height));
    const u32 width = std::clamp(static_cast<u32>(static_cast<float>(image.width) * fits + 0.5f), 1u, picture_.width), height = std::clamp(static_cast<u32>(static_cast<float>(image.height) * fits + 0.5f), 1u, picture_.height);
    while (image.width > width * 2 && image.height > height * 2) HalveImage(image);
    const Image part = Resized(image, width, height, false);
    auto pixels = std::make_shared<Image>(Image{picture_.width, picture_.height, {}});
    pixels->rgba.resize(size_t{picture_.width} * picture_.height * 4);
    const u32 left = (picture_.width - width) / 2, top = (picture_.height - height) / 2;
    for (u32 y = 0; y < height; ++y) std::memcpy(&pixels->rgba[(size_t{top + y} * picture_.width + left) * 4], &part.rgba[size_t{y} * width * 4], size_t{width} * 4);
    KeepLayers();
    layers_[static_cast<size_t>(active_)].pixels = std::move(pixels), layers_[static_cast<size_t>(active_)].source.reset();
  } else {
    const bool resized = image.width != picture_.width || image.height != picture_.height;
    KeepLayers(resized);
    for (size_t l = 1; resized && l < layers_.size(); ++l) layers_[l].pixels = std::make_shared<Image>(Resized(*layers_[l].pixels, image.width, image.height, false)), layers_[l].source.reset();
    layers_.front().pixels = std::make_shared<Image>(std::move(image));
  }
  ComposeAll();
  return true;
}

void PaintSheet::Enlarge() {
  if (!CanEnlarge() || stroking_) return;
  const u32 width = picture_.width * 2, height = picture_.height * 2;
  KeepLayers(true);
  for (size_t l = 0; l < layers_.size(); ++l) layers_[l].pixels = std::make_shared<Image>(Resized(*layers_[l].pixels, width, height, l == 0)), layers_[l].source.reset();
  ComposeAll();
}

}  // namespace ssx::launcher
