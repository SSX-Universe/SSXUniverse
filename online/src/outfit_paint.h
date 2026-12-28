#pragma once

#include "ssx/games/common/ea_shape.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"

#include <format>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ssx::online {

// What LoadPainted asks of a game's own reader of riders.
struct Painting {
  const std::map<std::string, Image>& paint;
  std::vector<OutfitTexture>& textures;
};

// Tells `to` of the pictures just read from a rider's texture file, and paints over those that are to be others. `folder` is
// the file as a mod has it, without its ending.
inline void PaintShapes(const Painting& to, const std::string& folder, const std::string& name, std::vector<games::common::ShapeImage>& shapes, bool onlyRacing = false) {
  for (size_t i = 0; i < shapes.size(); ++i) {
    games::common::ShapeImage& s = shapes[i];
    if (s.image.Empty()) continue;
    if (std::exchange(s.storedAlpha, false)) WidenAlpha(s.image);
    const OutfitTexture& t = to.textures.emplace_back(OutfitTexture{std::format("{}/{:04}.png", folder, i), shapes.size() > 1 ? std::format("{} {}", name, i + 1) : name, s.image, onlyRacing});
    if (const auto found = to.paint.find(t.path); found != to.paint.end() && !found->second.Empty()) s.image = found->second;
  }
}

}  // namespace ssx::online
