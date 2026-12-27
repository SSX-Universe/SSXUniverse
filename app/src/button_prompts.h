#pragma once

#include "ssx/platform/input.h"
#include "ssx/render/button_pictures.h"

#include <array>
#include <string>
#include <utility>
#include <vector>

namespace ssx::app {

// What to write on the keys for a game whose keys stand for these inputs of a controller (PadTracker::SetKeys).
render::KeyLabels LabelKeys(const std::vector<std::pair<platform::Key, std::string>>& keys);

// Which button's picture stands for each of a game's own, for controllers whose buttons do something else
// (PadTracker::SetPadBindings, whose pairs these are): the one that plays it.
using PadPictures = std::array<render::PromptButton, render::kPromptButtonCount>;
PadPictures PicturesOf(const std::vector<std::pair<platform::PadInput, platform::PadInput>>& played);

}  // namespace ssx::app
