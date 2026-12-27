#include "ssx/render/button_images.h"

#include <algorithm>
#include <utility>

namespace ssx::render {

void ButtonImages::Clear() {
  for (std::optional<CanvasImage>& image : images_) {
    if (image && !image->levels.empty()) DestroyCanvasImage(device_, *image);
    image.reset();
  }
}

void ButtonImages::Set(ButtonSet set, const KeyLabels& keys, bool swapped) {
  if (set == set_ && keys == keys_ && swapped == swapped_) return;
  Clear();
  set_ = set, keys_ = keys, swapped_ = swapped;
}

bool ButtonImages::Draw(Canvas& canvas, PromptButton button, const Rect& at, Color tint) {
  if (set_ == ButtonSet::Original || button >= PromptButton::Count || at.w <= 0.0f || at.h <= 0.0f) return false;
  if (moved_ && set_ != ButtonSet::Keyboard) button = (*moved_)[static_cast<size_t>(button)];
  std::optional<CanvasImage>& image = images_[static_cast<size_t>(button)];
  if (!image) {
    // Wide ones are the shoulder buttons. More pixels than a prompt has on the screen; the canvas picks a smaller level.
    const bool wide = button >= PromptButton::LeftShoulder && button <= PromptButton::RightTrigger;
    PromptButton shown = button;
    if (swapped_ && set_ != ButtonSet::Keyboard) shown = button == PromptButton::South ? PromptButton::East : button == PromptButton::East ? PromptButton::South : button;
    Image picture = DrawButtonPicture(set_, shown, wide ? 224 : 128, 128, font_, keys_[static_cast<size_t>(button)]);
    image = picture.rgba.empty() ? CanvasImage{} : MakeCanvasImage(device_, std::move(picture));
  }
  if (image->levels.empty()) return false;
  const float scale = std::min(at.w / static_cast<float>(image->width), at.h / static_cast<float>(image->height));
  const float w = static_cast<float>(image->width) * scale, h = static_cast<float>(image->height) * scale;
  canvas.DrawImage(*image, Rect(at.x + (at.w - w) * 0.5f, at.y + (at.h - h) * 0.5f, w, h), tint);
  return true;
}

}  // namespace ssx::render
