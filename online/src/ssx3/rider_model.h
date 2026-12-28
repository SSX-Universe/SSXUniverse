#pragma once

// An SSX 3 rider: the models and textures of what they wear, joined into one figure on one skeleton. Ported from the
// decomp's animation/animmodel.cpp (parts, bones) and render/ps2graphicsman.cpp's ResolveCharModel, and from the port's
// game/graphics_char.cpp, which reads the console's packets (games/ssx3/port).
#include "animations.h"
#include "pose.h"
#include "ssx/core/types.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/figure.h"

#include <array>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

struct RiderModel {
  Skeleton skeleton;
  online::Figure figure;
  std::vector<online::Figure> simpler;  // for farther away, on the same skeleton
};

// One thing a rider wears, unpacked from its file.
struct ModelFile {
  std::vector<u8> data;
  std::string name;  // of the model in it to use; the first if there is none of that name
  std::array<std::string, 2> simpler;  // and of those for farther away; not seen from there without one
};

// Puts them together, with textures from the shape files. False if there are no bones.
// `shines`: the effects' texture files, with the specular maps riders shine with.
// `closeUp`: with the head, eyes and hands for menus and scenes instead of those for riding.
// `change` gets the pictures of each of `textures`, by its number, before they are put on.
bool BuildRider(std::span<const ModelFile> models, std::span<const std::vector<u8>> textures, std::span<const std::vector<u8>> shines, bool closeUp, RiderModel& out, std::string* error,
                const std::function<void(size_t, std::vector<games::common::ShapeImage>&)>& change = {});

}  // namespace ssx::online::ssx3
