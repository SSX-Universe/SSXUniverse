#pragma once

#include "ssx/platform/input.h"
#include "ssx/render/button_pictures.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::app {

// What to write on the keys for a game whose keys stand for these inputs of a controller (PadTracker::SetKeys).
render::KeyLabels LabelKeys(const std::vector<std::pair<platform::Key, std::string>>& keys);

}  // namespace ssx::app
