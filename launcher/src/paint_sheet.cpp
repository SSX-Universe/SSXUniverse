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

}  // namespace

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
  std::shared_ptr<const Image>& pixels = layers_[static_cast<size_t>(active_)].pixels;
  if (pixels.use_count() > 1) pixels = std::make_shared<Image>(*pixels);
  return const_cast<Image&>(*pixels);  // made here, never const itself
}

// Before the layers themselves are changed. They share their pixels with the step until those are painted on.
void PaintSheet::KeepLayers(bool resized) {
  const size_t one = size_t{picture_.width} * picture_.height * 4;
  Keep({.layers = layers_, .active = active_, .state = state_, .bytes = resized ? one * layers_.size() : one});
}

void PaintSheet::SetActive(int index) {
  if (!stroking_) active_ = std::clamp(index, 0, LayerCount() - 1);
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
  fading_ = -1;
  undoBytes_ += step.bytes;
  undo_.push_back(std::move(step));
  while (undo_.size() > 1 && undoBytes_ > kMostUndo) undoBytes_ -= undo_.front().bytes, undo_.pop_front();
  state_ = ++lastState_;
}

void PaintSheet::Swap(Step& step) {
  fading_ = -1;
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
  bool any = false;
  Image& layer = Paintable();
  for (u32 y = top; y < bottom; ++y) {
    for (u32 x = left; x < right; ++x) {
      const Vec2 p((static_cast<float>(x) + 0.5f - from.x) * stretch, static_cast<float>(y) + 0.5f - from.y);
      const float t = length > 0.0f ? std::clamp((p.x * along.x + p.y * along.y) / length, 0.0f, 1.0f) : 0.0f;
      const float covers = std::clamp(radius + 0.5f - std::hypot(p.x - along.x * t, p.y - along.y * t), 0.0f, 1.0f);
      const size_t i = size_t{y} * picture_.width + x;
      const u8 mask = static_cast<u8>(covers * 255.0f + 0.5f);
      if (mask <= mask_[i]) continue;
      mask_[i] = mask, any = true;
      const float much = static_cast<float>(mask) / 255.0f * std::clamp(brush_.opacity, 0.0f, 1.0f);
      const u8 colour[3] = {brush_.colour.r, brush_.colour.g, brush_.colour.b};
      u8* to = &layer.rgba[i * 4];
      const u8* was = &before_.rgba[i * 4];
      if (active_ == 0) {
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
    layers_[static_cast<size_t>(active_)].pixels = std::move(pixels);
  } else {
    const bool resized = image.width != picture_.width || image.height != picture_.height;
    KeepLayers(resized);
    for (size_t l = 1; resized && l < layers_.size(); ++l) layers_[l].pixels = std::make_shared<Image>(Resized(*layers_[l].pixels, image.width, image.height, false));
    layers_.front().pixels = std::make_shared<Image>(std::move(image));
  }
  ComposeAll();
  return true;
}

void PaintSheet::Enlarge() {
  if (!CanEnlarge() || stroking_) return;
  const u32 width = picture_.width * 2, height = picture_.height * 2;
  KeepLayers(true);
  for (size_t l = 0; l < layers_.size(); ++l) layers_[l].pixels = std::make_shared<Image>(Resized(*layers_[l].pixels, width, height, l == 0));
  ComposeAll();
}

}  // namespace ssx::launcher
