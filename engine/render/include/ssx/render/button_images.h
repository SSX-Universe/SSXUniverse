#pragma once

#include "ssx/render/button_pictures.h"
#include "ssx/render/canvas.h"

#include <array>
#include <optional>
#include <span>

namespace ssx::render {

// The buttons of the player's choice for what draws on a canvas, each made when it is first needed.
class ButtonImages {
public:
  // `font` as for DrawButtonPicture; it has to stay.
  ButtonImages(rhi::Device& device, std::span<const u8> font) : device_(device), font_(font) {}
  ~ButtonImages() { Clear(); }
  ButtonImages(const ButtonImages&) = delete;
  ButtonImages& operator=(const ButtonImages&) = delete;

  // As often as wanted. `swapped`: South and East of a controller have changed places (the keys are as given).
  void Set(ButtonSet set, const KeyLabels& keys, bool swapped = false);
  // Which button of a controller does what each button did, where the player has moved some: its picture is the one shown.
  // Keys aren't affected, as they are given by what they do.
  using Moved = std::array<PromptButton, kPromptButtonCount>;
  void SetMoved(const std::optional<Moved>& moved) { moved_ = moved; }
  // Draws it as large as fits in `at`, or returns false if there is no picture of it: then what draws has its own.
  bool Draw(Canvas& canvas, PromptButton button, const Rect& at, Color tint = Color(1, 1, 1, 1));

private:
  void Clear();

  rhi::Device& device_;
  std::span<const u8> font_;
  ButtonSet set_ = ButtonSet::Original;
  KeyLabels keys_;
  bool swapped_ = false;
  std::optional<Moved> moved_;
  std::array<std::optional<CanvasImage>, kPromptButtonCount> images_;  // one without levels: there is none
};

}  // namespace ssx::render
