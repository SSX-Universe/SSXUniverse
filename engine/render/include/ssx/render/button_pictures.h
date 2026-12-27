#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"
#include "ssx/platform/input.h"

#include <array>
#include <span>
#include <string>

namespace ssx::render {

// The buttons a prompt can name, by position (South is the bottom face button), in the order of the host API's
// SsxPromptButton.
enum class PromptButton : u8 {
  South, East, West, North,
  LeftShoulder, RightShoulder, LeftTrigger, RightTrigger,
  Back, Start,
  LeftStick, RightStick,
  DPad, Up, Down, Left, Right,
  Count
};
inline constexpr size_t kPromptButtonCount = static_cast<size_t>(PromptButton::Count);

// Whose buttons prompts show. Original: each game's own pictures, so there is none here.
enum class ButtonSet : u8 { Original, PlayStation, Xbox, Switch, GameCube, Keyboard, Count };

// The key for each button, for ButtonSet::Keyboard, by the platform layer's name for it (platform::KeyLabel, all of which
// have a picture). Four with tabs between them are drawn as a group: up, left, down, right. An empty one has no key. The
// mouse's parts are named "Left Mouse", "Right Mouse", "Middle Mouse", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down",
// and "Mouse" for moving it.
using KeyLabels = std::array<std::string, kPromptButtonCount>;

// Draws the picture of a button, all by ourselves: no console maker's artwork is in it. It fills as much of
// width x height as its shape allows, centred, on nothing. An empty image where the set has no such button (a GameCube
// controller has no Select) or no picture of its own (Original).
// `font` is a TrueType file's bytes, for the letters.
Image DrawButtonPicture(ButtonSet set, PromptButton button, u32 width, u32 height, std::span<const u8> font, const std::string& keyLabel = {});

// The picture for something on a controller: a stick's for each way it is pushed and for pressing it in.
PromptButton PromptButtonOf(platform::PadInput input);
// What it is called on a controller of `set`, such as "Cross" or "Left stick up". Those that aren't a controller's
// (Original, Keyboard) are called as on PlayStation.
std::string PadInputName(ButtonSet set, platform::PadInput input);

}  // namespace ssx::render
