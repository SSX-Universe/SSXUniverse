#include "effect_pictures.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/filesystem.h"
#include "visualfx/fxloader.h"

#include <algorithm>
#include <iterator>

namespace ssx::online::tricky {

std::vector<Image> ThrownPictures(const std::string& filesDir) {
  std::vector<Image> out(std::size(game::kParticleTextures));
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> shapes;
  std::string error;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/PARTICLE.SSH"), bytes) || !games::common::ReadShapeFile(bytes, shapes, &error)) {
    log::Warn("SSX Tricky: the pictures of its effects can't be read. {}", error);
    return out;
  }
  for (size_t i = 0; i < out.size(); ++i) {
    const auto named = std::find_if(shapes.begin(), shapes.end(), [&](const games::common::ShapeImage& s) { return s.shortName == game::kParticleTextures[i]; });
    if (named == shapes.end()) continue;
    out[i] = named->image;
    if (named->storedAlpha) online::WidenAlpha(out[i]);
  }
  return out;
}

}  // namespace ssx::online::tricky
