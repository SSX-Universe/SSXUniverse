#pragma once

#include "ssx/core/types.h"
#include "ssx/online/course.h"

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "ssx/games/common/ea_shape.h"

namespace ssx::online::ssx3 {

// The pictures the game's effects are drawn with, by their short names. One is added to the course when first needed.
class EffectTextures {
public:
  explicit EffectTextures(const std::string& filesDir) : filesDir_(filesDir) {}  // which must outlive it
  i32 Find(std::string_view name, online::Course& course);  // in Course::textures; -1 if there is none

private:
  void Load();

  const std::string& filesDir_;
  std::vector<games::common::ShapeImage> shapes_;
  std::unordered_map<std::string, i32> index_;
};

// How the game draws shadows, glints and clouds of fog on any of its courses, and what boards leave in its snow.
void SetLook(EffectTextures& effects, online::Course& course);

}  // namespace ssx::online::ssx3
