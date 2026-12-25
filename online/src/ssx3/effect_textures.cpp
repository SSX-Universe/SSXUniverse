#include "effect_textures.h"

#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <utility>

namespace ssx::online::ssx3 {

i32 EffectTextures::Find(std::string_view name, online::Course& course) {
  if (const auto known = index_.find(std::string(name)); known != index_.end()) return known->second;
  if (shapes_.empty()) Load();
  i32 at = -1;
  if (const games::common::ShapeImage* shape = games::common::FindShape(shapes_, name); shape && !shape->image.Empty()) {
    at = static_cast<i32>(course.textures.size());
    course.textures.push_back(shape->image);
    if (shape->storedAlpha) online::WidenAlpha(course.textures.back());
  }
  index_.emplace(name, at);
  return at;
}

void EffectTextures::Load() {
  for (const char* file : {"DATA/TEXTURES/PARTICLE.SSH", "DATA/TEXTURES/EFFECTS.SSH"}) {
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    if (!platform::ReadFile(platform::JoinPath(filesDir_, file), bytes) || !games::common::ReadShapeFile(bytes, shapes)) continue;
    for (games::common::ShapeImage& s : shapes) shapes_.push_back(std::move(s));
  }
  if (shapes_.empty()) shapes_.emplace_back();  // none: don't look again
}

void SetLook(EffectTextures& effects, online::Course& course) {
  course.look = {
      .shadow = 38.0f / 255.0f,  // cRider::RenderShadow's 0.3, of the console's 128
      .mirrorTurns = -0.05f,
      .largestParticle = 0.29f,
      .puffNearest = 5.0f, .puffNear = 25.0f, .puffFar = 180.0f, .puffFurthest = 250.0f,
      .glintReach = 30.0f, .glintSize = 0.1f, .glintLargest = 3.0f / 224.0f, .glintTurns = 0.45f,
  };
  // cBoardTrail's settings (render/renderToggles.cpp); the game lights a track as the snow there is, a little brighter
  // (Render_VisualFX_RenderState_ColourScale).
  course.tracks = {.texture = effects.Find("btrl", course), .inner = 0.25f, .base = 0.375f, .crest = 0.05f, .crestVaries = 0.15f, .brightness = 1.09f,
                   .spacing = 1.1f, .points = 50, .fading = 16};
}

}  // namespace ssx::online::ssx3
