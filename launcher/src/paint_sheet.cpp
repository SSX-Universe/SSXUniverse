#include "ssx/launcher/paint_sheet.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace ssx::launcher {
namespace {

constexpr int kAlike = 20;  // how far a channel may be from the one that was pressed for Fill to go on

Image Scaled(const Image& from, u32 width, u32 height) {
  if (from.width == width && from.height == height) return from;
  Image out{width, height, {}};
  out.rgba.resize(size_t{width} * height * 4);
  // Which two pixels a place is between, and how far on the way to the second, of 256.
  struct Between {
    u32 a = 0, b = 0, t = 0;
  };
  const auto places = [](u32 to, u32 of) {
    std::vector<Between> all(to);
    for (u32 i = 0; i < to; ++i) {
      const float at = std::clamp((static_cast<float>(i) + 0.5f) * static_cast<float>(of) / static_cast<float>(to) - 0.5f, 0.0f, static_cast<float>(of - 1));
      const u32 first = static_cast<u32>(at);
      all[i] = {first, std::min(first + 1, of - 1), static_cast<u32>((at - static_cast<float>(first)) * 256.0f)};
    }
    return all;
  };
  const std::vector<Between> across = places(width, from.width), down = places(height, from.height);
  u8* to = out.rgba.data();
  for (const Between& v : down) {
    const u8* const upper = &from.rgba[size_t{v.a} * from.width * 4];
    const u8* const lower = &from.rgba[size_t{v.b} * from.width * 4];
    for (const Between& u : across) {
      for (size_t c = 0; c < 4; ++c) {
        const u32 above = upper[u.a * 4 + c] * (256 - u.t) + upper[u.b * 4 + c] * u.t, below = lower[u.a * 4 + c] * (256 - u.t) + lower[u.b * 4 + c] * u.t;
        *to++ = static_cast<u8>((above * (256 - v.t) + below * v.t + 32768) >> 16);
      }
    }
  }
  return out;
}

PaintSheet::Area Both(const PaintSheet::Area& a, const PaintSheet::Area& b) {
  if (a.Empty()) return b;
  if (b.Empty()) return a;
  const u32 x = std::min(a.x, b.x), y = std::min(a.y, b.y);
  return {x, y, std::max(a.x + a.width, b.x + b.width) - x, std::max(a.y + a.height, b.y + b.height) - y};
}

u8 Mixed(u8 from, u8 to, float t) { return static_cast<u8>(std::lerp(static_cast<float>(from), static_cast<float>(to), t) + 0.5f); }

}  // namespace

PaintSheet::PaintSheet(Image picture, Image original) : picture_(std::move(picture)), original_(std::move(original)) {
  FitOriginal();
  dirty_ = Everything();
}

void PaintSheet::FitOriginal() { fitted_ = Scaled(original_.Empty() ? picture_ : original_, picture_.width, picture_.height); }

void PaintSheet::Touch(const Area& area) {
  dirty_ = Both(dirty_, area);
  ++revision_;
}

PaintSheet::Area PaintSheet::TakeDirty() { return std::exchange(dirty_, {}); }

PaintSheet::Step PaintSheet::Taken(const Image& from, const Area& area) const {
  Step step{.area = area, .pixels = {area.width, area.height, {}}, .state = state_};
  step.pixels.rgba.resize(size_t{area.width} * area.height * 4);
  for (u32 y = 0; y < area.height; ++y) std::memcpy(&step.pixels.rgba[size_t{y} * area.width * 4], &from.rgba[(size_t{area.y + y} * from.width + area.x) * 4], size_t{area.width} * 4);
  return step;
}

void PaintSheet::Keep(Step step) {
  redo_.clear();
  undoBytes_ += step.pixels.rgba.size();
  undo_.push_back(std::move(step));
  while (undo_.size() > 1 && undoBytes_ > kMostUndo) undoBytes_ -= undo_.front().pixels.rgba.size(), undo_.pop_front();
  state_ = ++lastState_;
}

void PaintSheet::Swap(Step& step) {
  if (step.whole) {
    const bool resized = step.pixels.width != picture_.width || step.pixels.height != picture_.height;
    std::swap(step.pixels, picture_);
    if (resized) FitOriginal();
    step.area = Everything();
  } else {
    for (u32 y = 0; y < step.area.height; ++y) {
      const auto row = step.pixels.rgba.begin() + static_cast<std::ptrdiff_t>(size_t{y} * step.area.width * 4);
      std::swap_ranges(row, row + static_cast<std::ptrdiff_t>(size_t{step.area.width} * 4), picture_.rgba.begin() + static_cast<std::ptrdiff_t>((size_t{step.area.y + y} * picture_.width + step.area.x) * 4));
    }
  }
  std::swap(step.state, state_);
  if (step.whole) dirty_ = {};
  Touch(step.area);
}

void PaintSheet::Undo() {
  if (!CanUndo()) return;
  Step step = std::move(undo_.back());
  undo_.pop_back();
  undoBytes_ -= step.pixels.rgba.size();
  Swap(step);
  redo_.push_back(std::move(step));
}

void PaintSheet::Redo() {
  if (!CanRedo()) return;
  Step step = std::move(redo_.back());
  redo_.pop_back();
  Swap(step);
  undoBytes_ += step.pixels.rgba.size();
  undo_.push_back(std::move(step));
}

void PaintSheet::Begin(const Brush& brush) {
  if (stroking_) End();
  stroking_ = true;
  brush_ = brush;
  before_ = picture_;
  mask_.assign(size_t{picture_.width} * picture_.height, 0);
  stroke_ = {};
}

void PaintSheet::Line(Vec2 from, Vec2 to) {
  if (!stroking_) return;
  const float radius = std::max(brush_.width, 1.0f) * 0.5f, reach = radius + 1.0f;
  const auto low = [&](float a, float b, u32 of) { return static_cast<u32>(std::clamp(std::floor(std::min(a, b) - reach), 0.0f, static_cast<float>(of))); };
  const auto high = [&](float a, float b, u32 of) { return static_cast<u32>(std::clamp(std::ceil(std::max(a, b) + reach), 0.0f, static_cast<float>(of))); };
  const u32 left = low(from.x, to.x, picture_.width), right = high(from.x, to.x, picture_.width), top = low(from.y, to.y, picture_.height), bottom = high(from.y, to.y, picture_.height);
  if (left >= right || top >= bottom) return;
  const Vec2 along = to - from;
  const float length = along.x * along.x + along.y * along.y;
  bool any = false;
  for (u32 y = top; y < bottom; ++y) {
    for (u32 x = left; x < right; ++x) {
      const Vec2 p = Vec2(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) - from;
      const float t = length > 0.0f ? std::clamp((p.x * along.x + p.y * along.y) / length, 0.0f, 1.0f) : 0.0f;
      const float covers = std::clamp(radius + 0.5f - std::hypot(p.x - along.x * t, p.y - along.y * t), 0.0f, 1.0f);
      const size_t i = size_t{y} * picture_.width + x;
      const u8 mask = static_cast<u8>(covers * 255.0f + 0.5f);
      if (mask <= mask_[i]) continue;
      mask_[i] = mask, any = true;
      const float much = static_cast<float>(mask) / 255.0f * std::clamp(brush_.opacity, 0.0f, 1.0f);
      const u8 colour[3] = {brush_.colour.r, brush_.colour.g, brush_.colour.b};
      for (size_t c = 0; c < (brush_.erase ? 4u : 3u); ++c) picture_.rgba[i * 4 + c] = Mixed(before_.rgba[i * 4 + c], brush_.erase ? fitted_.rgba[i * 4 + c] : colour[c], much);
    }
  }
  if (!any) return;
  const Area area{left, top, right - left, bottom - top};
  stroke_ = Both(stroke_, area);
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
  Keep(Taken(picture_, area));
  const u8 to[3] = {colour.r, colour.g, colour.b};
  for (u32 y = area.y; y < area.y + area.height; ++y) {
    for (u32 x = area.x; x < area.x + area.width; ++x) {
      const size_t i = size_t{y} * w + x;
      for (size_t c = 0; found[i] && c < 3; ++c) picture_.rgba[i * 4 + c] = Mixed(picture_.rgba[i * 4 + c], to[c], std::clamp(opacity, 0.0f, 1.0f));
    }
  }
  Touch(area);
}

bool PaintSheet::Replace(Image image) {
  if (image.Empty() || std::max(image.width, image.height) > kLongest || image.rgba.size() != size_t{image.width} * image.height * 4) return false;
  End();
  Step step{.area = Everything(), .pixels = std::exchange(picture_, std::move(image)), .whole = true, .state = state_};
  if (step.pixels.width != picture_.width || step.pixels.height != picture_.height) FitOriginal();
  Keep(std::move(step));
  dirty_ = {};
  Touch(Everything());
  return true;
}

void PaintSheet::Enlarge() {
  if (CanEnlarge() && !stroking_) Replace(Scaled(picture_, picture_.width * 2, picture_.height * 2));
}

}  // namespace ssx::launcher
