#pragma once

// The things of SSX (2000)'s menus: its front end is a small course of its own (DATA/FEART/TRACK/BXFE3D), whose panels, icons
// and names hang in front of a camera that never moves.
#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/online/course.h"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online::ssx1 {

struct MenuTriangle {
  std::array<Vec3, 3> corners;  // from MenuThing::at, as the thing stands there, in the game's units: x away from the eye, y down, z to the left
  std::array<Vec2, 3> uv;
  i32 picture = -1;  // of MenuScene::pictures
};
struct MenuThing {
  Vec3 at;
  std::vector<MenuTriangle> triangles;
};
struct MenuScene {
  std::vector<Image> pictures;
  std::map<int, MenuThing> things;  // by the game's number for each (its part of the course << 8 | its place there)
};

// The things with these numbers. Nothing (with `error`) if one is missing or a file can't be read.
std::optional<MenuScene> LoadMenuScene(const std::string& filesDir, std::span<const int> things, std::string* error);

}  // namespace ssx::online::ssx1
