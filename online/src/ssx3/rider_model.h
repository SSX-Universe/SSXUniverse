#pragma once

// An SSX 3 rider: the models and textures of what they wear, joined into one figure on one skeleton. Ported from the
// decomp's animation/animmodel.cpp (parts, bones) and render/ps2graphicsman.cpp's ResolveCharModel, and from the port's
// game/graphics_char.cpp, which reads the console's packets (games/ssx3/port).
#include "pose.h"
#include "ssx/core/types.h"
#include "ssx/online/figure.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

// The parts whose names the game never gave; 15 to 29 hang from the head, 30 to 34 from the body and the rest from the legs.
inline constexpr u8 kBodyPart = 0, kBoardPart = 1;

struct Bone {
  std::string name;
  u8 part = 0;
  i32 parent = -1;  // in the skeleton; -1 for one that is placed by where the rider or the board is
  bool rider = false;  // placed by the rider's animation from where the rider is (a part that hangs from no other)
  bool moves = false, turns = false;  // what an animation says about it: three channels for each
  size_t channel = 0;                 // the first of them, in its part's
  size_t mirrorChannel = 0;           // and of the bone that is the other way round when riding the other way
  std::array<u8, 4> mirrorTurn{0, 1, 2, 3};  // which part of the rotation x, y, z and w then are; 4 and up with the sign changed
  online::Vec3 mirrorPlace{1, 1, 1};
  Pose rest;
};

// What an animation says about a part's shapes: one channel for each, before any of the part's bones.
struct ShapePart {
  u8 part = 0;
  size_t first = 0;         // in the figure's
  std::vector<u32> mirror;  // for each, the one that stands for it when riding the other way
};

struct Skeleton {
  std::vector<Bone> bones;
  std::vector<ShapePart> shapes;
  size_t shapeCount = 0;
  i32 Find(u8 part, std::string_view name) const;
  bool Has(u8 part) const;
};

struct RiderModel {
  Skeleton skeleton;
  online::Figure figure;
};

// One thing a rider wears, unpacked from its file.
struct ModelFile {
  std::vector<u8> data;
  std::string name;  // of the model in it to use; the first if there is none of that name
};

// Puts them together, with textures from the shape files. False if there are no bones.
bool BuildRider(std::span<const ModelFile> models, std::span<const std::vector<u8>> textures, RiderModel& out, std::string* error);

}  // namespace ssx::online::ssx3
