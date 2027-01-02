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
  Vec2 uvFrom, uvTo{1, 1};
  // Of a glare:
  bool upright = false;   // it doesn't turn
  float grows = 0.0f;     // m: its radius is up to this much more, the nearer it is to the middle of the view
  float before = 0.0f;    // m: how far in front of the lamp it has to be open; 0 for its radius
  float furthest = 0.0f;  // m: it fades to nothing over the farther half of this; 0 for never
  u32 most = 0;           // only the nearest so many such glares in view are drawn at once; 0 for all
};

// The sun's light in the picture, with the flares it makes in a lens. The sky has its own picture of the sun.
struct CourseSun {
  i32 texture = -1;  // none: no sun
  Vec3 direction{1, 0, 0};
  Vec3 colour{1, 1, 1};
  float strength = 1.0f;
  float size = 1.0f;     // of half the picture's height
  float flares = 1.0f;   // how bright they are
  Vec2 uvFrom, uvTo{1, 1};
  bool zooms = false;    // `size` is of its distance instead, so that it is larger through a narrower view
  // Rays from it to the picture's edges (Course::sunRays), the more faint the further out.
  i32 rayTexture = -1;   // plain white; none: no rays
  Vec3 rayColour{1, 1, 1};
  float rayStrength = 0.0f;
  float blendRate = 1.5f;
};

// Where one of the sun's rays begins, the one before it ends: radians round the picture, clockwise from the right.
struct CourseSunRay {
  float angle = 0.0f;
  float strength = 1.0f;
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

// How a course's game draws what hangs in its air and lies on its ground, where that is the same all over the course. What
// a game leaves out it doesn't have: there are no usual values.
struct CourseLook {
  float shadow = 0.0f;           // how much of the picture's light a rider's shadow takes away, 0 to 1
  // m: riders hide what is at most this much nearer than they are, so that a board isn't lost in uneven ground.
  float ridersNearer = 0.0f;
  float mirrorTurns = 0.0f;      // radians a metre: how fast what the ground mirrors slides by
  float largestParticle = 1.0f;  // of half the picture's height, so that none fills it
  // Clouds of fog thin out between these distances (m), and right around the eye.
  float puffNearest = 0.0f, puffNear = 0.0f, puffFar = 1000.0f, puffFurthest = 1000.0f;
  // Glints: how far they are seen (m), their size (m) and the most of half the picture's height one fills, and how fast
  // they change as the eye moves (radians a metre).
  float glintReach = 0.0f, glintSize = 0.1f, glintLargest = 1.0f, glintTurns = 0.0f;
  // How far the course is drawn around the eye (m), where its game doesn't show all of it at once; 0 for all of it.
  float drawDistance = 0.0f;
};

// What a rider throws up or trails behind them, as their style of play has it after a step: pictures that face the eye, and
// ribbons. Pictures are numbers in Style::LoadPictures, and `moved` is how far something came in that step (m), for when
// the eye sees it between two.
struct RiderSpray {
  struct Puff {
    i32 picture = -1;
    Vec3 place, moved;
    float radius = 0.1f;  // m
    std::array<float, 4> colour{1, 1, 1, 1};
    SpriteBlend blend = SpriteBlend::Alpha;
    Vec2 uvFrom{0, 0}, uvTo{1, 1};  // the part of the picture: its upper left and lower right on the screen
    float tall = 1.0f;              // how high it is for its width
    i32 viewer = -1;                // the rider whose player alone sees it, below 0 for everybody
  };
  struct Edge {
    Vec3 place, moved;
    Vec2 uv;
    std::array<float, 4> colour{1, 1, 1, 1};  // over 1 is brighter than the picture
  };
  struct Ribbon {
    i32 picture = -1;          // below 0 for plain colour
    u32 first = 0, count = 0;  // in `edges`: one on each side in turn
    SpriteBlend blend = SpriteBlend::Alpha;
    bool repeats = false;      // the picture goes on past its ends, both ways; without it only along u
    bool onGround = false;     // drawn on the course before anybody who stands on it, such as a track
    float nearer = 0.0f;       // m it is moved towards the eye, so that uneven ground doesn't cover it
    i32 viewer = -1;           // as of a puff
  };
  std::vector<Puff> puffs;
  std::vector<Edge> edges;
  std::vector<Ribbon> ribbons;
};

// Snow falling around the eye.
struct CourseSnowfall {
  float flakes = 0.0f;      // how many in each of the few boxes around the eye, which are 15 to 30 m wide
  float flakeSize = 0.03f;  // metres from the middle to an edge
  Vec3 flakeColour{1, 1, 1};
  float flakeStrength = 1.0f;
  float drifts = 0.0f;      // how many soft clouds of loose snow blow past, the same way
  float driftSize = 5.0f;   // metres from the middle to an edge
  Vec3 driftColour{1, 1, 1};
  float driftStrength = 0.06f;
  float wind = 0.0f, driftWind = 0.0f;  // m/s
  float windDirection = 0.0f;           // radians from +x towards +y
  float gusts = 0.0f;                   // 0 a steady wind to 1 any way at all
  float fall = 2.0f, driftFall = 1.0f;  // m/s
  // m: the flakes are spread evenly instead, all of them in one box that reaches this far each way, and fade towards that.
  float reach = 0.0f;
  bool glows = false;  // they add their light to what is behind them
  // How many `flakes` there would be in the few boxes if it snowed as hard there as in the even one.
  float Thickness() const {
    constexpr float kBoxes = 2.0f / (15.0f * 15.0f * 15.0f) + 1.0f / (20.0f * 20.0f * 20.0f) + 1.0f / (30.0f * 30.0f * 30.0f);
    return reach > 0.0f ? flakes / (8.0f * reach * reach * reach * kBoxes) : flakes;
  }
  float blendRate = 1.5f;
};

}  // namespace ssx::online
