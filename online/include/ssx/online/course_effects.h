#pragma once

#include "ssx/core/math.h"
#include "ssx/core/types.h"
#include "ssx/online/placement.h"

#include <array>
#include <vector>

namespace ssx::online {

// What hangs in a course's air: light around lamps, the sun, clouds of fog, steam, sparks and falling snow. All of it is
// drawn as pictures that face the eye. Textures are in Course::textures; colours are 0 to 1, and may be brighter.

// Brighten multiplies what is under it, by up to two.
enum class SpriteBlend : u8 { Alpha, Add, Subtract, Brighten };

// The light around a lamp, or a shine on something.
struct CourseHalo {
  i32 texture = -1;
  Vec3 place;        // in the motion's space, or the course's
  i32 motion = -1;   // in Course::motions
  float radius = 1.0f;
  Vec3 colour{1, 1, 1};
  float strength = 1.0f;
  float spin = 0.0f;     // radians a second
  bool twin = false;     // a second one turns the other way
  // Drawn whole, fading as the lamp goes behind something and turning as it crosses the view. Otherwise whatever is
  // in front of it cuts it off.
  bool glare = false;
};

// The sun's light in the picture, with the flares it makes in a lens. The sky has its own picture of the sun.
struct CourseSun {
  i32 texture = -1;  // none: no sun
  Vec3 direction{1, 0, 0};
  Vec3 colour{1, 1, 1};
  float strength = 1.0f;
  float size = 1.0f;     // of half the picture's height
  float flares = 1.0f;   // how bright they are
  float blendRate = 1.5f;
};

// One of the sun's flares, on the line from the picture's middle to the sun.
struct CourseFlare {
  i32 texture = -1;
  Vec2 uvFrom, uvTo{1, 1};
  float along = 0.0f;  // 0 the middle, 1 the sun
  float size = 0.1f;   // of half the picture's height
  Vec3 colour;
  float strength = 1.0f;
};

// One ball of a cloud of fog.
struct CoursePuff {
  i32 texture = -1;
  Vec3 place;
  float radius = 1.0f;
  Vec3 colour{1, 1, 1};
  float strength = 1.0f;
};

// Something that gives off particles without end: steam, sparks, spray.
struct CourseEmitter {
  std::vector<i32> textures;  // more than one: shown in turn
  float texturesPerSecond = 0.0f;
  SpriteBlend blend = SpriteBlend::Alpha;
  u32 count = 1;         // in the air at a time
  u32 trail = 1;         // how many times each is drawn, each `trailStep` seconds behind the one before and fainter
  float trailStep = 0.0f;
  float pace = 1.0f;     // how much faster than the clock they live and move
  float life = 1.0f, lifeRange = 0.0f;  // seconds, at a pace of 1
  float size = 1.0f, endSize = 1.0f, sizeRange = 0.0f;  // metres from the middle to an edge
  Vec3 place;
  std::array<Vec3, 2> spread;  // they start up to half of each away, either way
  Vec3 velocity;               // m/s, and up to half of each of these more or less
  std::array<Vec3, 3> velocitySpread;
  Vec3 force;
  std::array<float, 4> colour{1, 1, 1, 1}, endColour{1, 1, 1, 0};  // r, g, b, opacity
  std::array<std::array<float, 4>, 2> colourSpread{};
};

// Where a crowd's cameras flash, about every `pause` seconds.
struct CourseFlashes {
  i32 texture = -1;
  Vec3 middle, across, up;  // anywhere up to `across` and `up` either way from the middle
  float radius = 1.0f;
  float pause = 1.9f;
};

// A grain of snow that catches the light when it faces the eye. The ones near each other are kept together.
struct CourseGlint {
  Vec3 place, facing;
};
struct CourseGlints {
  Vec3 middle;
  float radius = 0.0f;  // all of them are this close to it
  u32 first = 0, count = 0;
};
// How many of them show.
struct CourseGlitter {
  float part = 0.0f;  // 0 to 1
  float blendRate = 1.5f;
};

// Snow falling around the eye.
struct CourseSnowfall {
  float flakes = 0.0f;      // how thick: 0 none, 1 a flake in every couple of cubic metres
  float flakeSize = 0.03f;  // metres from the middle to an edge
  Vec3 flakeColour{1, 1, 1};
  float flakeStrength = 1.0f;
  float drifts = 0.0f;      // how much loose snow blows past in soft clouds, the same way
  Vec3 driftColour{1, 1, 1};
  float driftStrength = 0.06f;
  float wind = 0.0f, driftWind = 0.0f;  // m/s
  float windDirection = 0.0f;           // radians from +x towards +y
  float gusts = 0.0f;                   // 0 a steady wind to 1 any way at all
  float fall = 2.0f;                    // m/s, for the flakes; the drifts sink half as fast
  float blendRate = 1.5f;
};

}  // namespace ssx::online
