#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/core/types.h"
#include "ssx/online/areas.h"
#include "ssx/online/route.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/course_motion.h"
#include "ssx/online/ground.h"
#include "ssx/online/things.h"
#include "ssx/online/vec3.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

// A course in SSX Online's own terms: metres, z up, nothing of the game it came from (docs/adr/0006). A game's content
// reader (content.h) fills one in from the player's install; the engine draws and, later, rides it.
//
namespace ssx::online {

// The value that stands for 1.0 in a baked colour (a vertex's, or a light map's alpha), which can brighten to almost 2.
inline constexpr u8 kLightOne = 128;

struct CourseVertex {
  Vec3 position;
  Vec2 uv;
  Vec2 lightUv;                                             // in the material's light map
  u8 colour[4] = {kLightOne, kLightOne, kLightOne, kLightOne};  // r, g, b, a: baked light, kLightOne = 1.0
  // 0 to 255 for -1 to 1, only for surfaces that reflect; the last is light added on top, 255 for 1.0.
  u8 normal[4] = {128, 128, 255, 0};
};

void SetNormal(CourseVertex& vertex, Vec3 normal);

enum class CourseBlend : u8 {
  Opaque,
  Cutout,  // blended at its edges, but still hides what is behind it (fences, branches)
  Alpha,   // over what is behind it
  Add,     // light on top of what is behind it
};

// What a shiny surface mirrors: a picture of the surroundings, added to the surface's own.
enum class CourseReflection : u8 {
  None,
  Around,  // as a sphere would show it, by which way the surface is turned from the eye
  Ground,  // the same but fixed to the ground, sliding a little as the eye passes over
};

struct CourseMaterial {
  i32 texture = -1;   // in Course::textures, or -1 for plain white
  // In Course::lightMaps, or -1. Its colour is taken off the texture's and the rest is multiplied by its alpha
  // (kLightOne = 1.0), so it can both shade and brighten.
  i32 lightMap = -1;
  CourseBlend blend = CourseBlend::Opaque;
  bool clampU = false;
  bool clampV = false;
  float alphaCutoff = 0.0f;  // what is less opaque than this isn't drawn at all
  bool hides = false;        // with Alpha: what is drawn later doesn't show through it, its own back included
  CourseReflection reflects = CourseReflection::None;
  bool reflectsByAlpha = false;  // only where the texture is opaque, and as much; otherwise all over
  float reflectsBy = 1.0f;       // how much of it, 0 to 1
  i32 reflection = -1;           // the picture, in Course::textures
  CourseScroll scroll;
  i32 flipbook = -1;         // in Course::flipbooks, in place of `texture`
  friend bool operator==(const CourseMaterial&, const CourseMaterial&) = default;
};

// Triangles of one material. Both sides are drawn.
struct CoursePart {
  u32 material = 0;
  u32 firstIndex = 0;
  u32 indexCount = 0;
  Vec3 centre;  // what see-through parts are sorted by
  i32 motion = -1;  // in Course::motions: what moves it, its vertices and centre being in that one's space
  i32 thing = -1;   // in Course::things: what it is part of, its vertices and centre being in the space of the thing's
  u32 piece = 0;    // piece
  u8 look = 0;      // only there while the thing has this look (ThingNow::look)
};

struct CourseMesh {
  std::vector<CourseVertex> vertices;
  std::vector<u32> indices;
  std::vector<CoursePart> parts;
};

// Light from all around on something that moves, by which way its surface faces: a constant, then what the squares and the
// products of the normal's parts, and the parts themselves, add to it.
struct LightAround {
  // A light that falls off with the angle alone, for a game that lights its characters with a few of them.
  struct Beam {
    Vec3 from;    // unit length
    Vec3 colour;  // black: none
  };
  std::array<Vec3, 10> terms{Vec3{0.62f, 0.62f, 0.62f}, {}, {}, {}, {}, {}, {}, {}, {}, {0.3f, 0.3f, 0.3f}};
  std::array<Beam, 3> beams{};

  Vec3 At(Vec3 n) const {
    Vec3 light = Smooth(n);
    for (const Beam& b : beams) light = light + b.colour * std::max(Dot(n, b.from), 0.0f);
    return light;
  }
  Vec3 Smooth(Vec3 n) const {
    return terms[0] + terms[1] * (n.x * n.x) + terms[2] * (n.y * n.y) + terms[3] * (n.z * n.z) + terms[4] * (n.x * n.y) + terms[5] * (n.x * n.z) +
           terms[6] * (n.y * n.z) + terms[7] * n.x + terms[8] * n.y + terms[9] * n.z;
  }
  // More light, from one way (`from`, unit length): as much of it as dull surfaces send back.
  void Add(Vec3 from, Vec3 colour);
};

// The light on riders: out in the sun, in the shade and inside, such as in a tunnel, and how much their edges glow.
struct CourseRiderLight {
  LightAround sun, shade, inside;
  float strength = 1.0f;  // of the sun's share, where the sun gets to them
  float rim = 0.5f;
  float blendRate = 1.5f;
  // For a game that lights a rider with only so many lights: these and the course's lamps, the strongest of them there.
  std::array<LightAround::Beam, 3> beams{};
  Vec3 steady;  // light from all around that lamps which colour the others (CourseLamp::tints) leave as it is
  bool strongestOnly = false;
};

// A lamp, which lights whoever comes near. What stands around it has its light baked in.
struct CourseLamp {
  Vec3 place;
  Vec3 direction;         // which way it shines (unit length); none: all round
  Vec3 colour{1.0f, 1.0f, 1.0f};
  float strength = 1.0f;  // a metre away and nearer
  float reach = 50.0f;    // m: nothing beyond
  float fadesFrom = 50.0f;  // m: it fades to nothing from here to its reach
  float inner = -1.0f, outer = -1.0f;  // a beam's: the cosines it is at its brightest within, and nothing beyond
  u8 falloff = 2;         // it loses strength with the distance to this power
  u8 narrowing = 0;       // and from the middle of its beam outwards with the cosine to this one
  float narrows = 0.0f;   // or with the cosine c as c / (narrows + (1 - narrows) c): 0 for not at all
  // It gives no light of its own but colours all the others there: `colour`, below 0 to take away, is added to white.
  bool tints = false;
  bool tinted = true;     // whether such lamps colour this one
};
// How strong it is at a place, and which way it is seen from there.
float LampAt(const CourseLamp& lamp, Vec3 place, Vec3& towards);

// Which lamps reach where, for a game that says so: squares seen from above, in rows from the corner where x and y are least.
// Without it (size 0) a lamp reaches as far as its own reach. A place outside goes by the nearest square.
struct CourseLampMap {
  Vec3 corner;
  float size = 0.0f;  // m, of a square's side
  u32 across = 0, down = 0;
  std::vector<u32> first;  // of each square in `lamps`, and one more for the end
  std::vector<u32> lamps;  // in Course::lamps
  std::span<const u32> At(Vec3 place) const;
};

// What boards leave in the snow: a texture across the track, from the outer edge of the snow pushed aside to the left to
// that on the right, which shades what is under it.
struct CourseTracks {
  i32 texture = -1;  // in Course::textures; none: no tracks
  float inner = 0.0f, base = 0.0f;  // how far across the texture the crest of that snow is, and the board's edge
  float crest = 0.0f;         // m from the board's edge to the crest, at least
  float crestVaries = 0.0f;   // and up to this much more
  float brightness = 1.0f;
  float spacing = 1.0f;       // m between two of its points, when straight
  u32 points = 50, fading = 1;  // how long it is, and how much of that fades out
};

// Haze that thickens with distance. Nothing at `nearDistance`; thickest from `farDistance` on.
struct CourseFog {
  Vec3 colour;            // r, g, b, 0 to 1
  float nearDistance = 1.0f;
  float farDistance = 1000.0f;
  float density = 0.0f;   // at the far distance, exp(-density) of the picture is left
  float blendRate = 1.5f;
};

// Bright parts of the picture that spill over what is around them: a small copy of the picture, less `threshold`, is
// blurred step by step, each half the size of the last, and the two widest are added back.
struct CourseGlow {
  float threshold = 0.5f;  // off the copy's brightness, after `gain`
  float gain = 1.0f;       // the copy's brightness
  float blurGain = 1.0f;   // and how much of it each blur keeps
  float picture = 1.0f;    // what the picture itself is dimmed to when a copy is added
  float wide = 0.0f;       // how much of the two copies is added; nothing glows with both at 0
  float widest = 0.0f;
  float blendRate = 1.5f;
};

// The whole picture's colours: times `scale`, then plus `add`.
struct CourseTint {
  Vec3 scale{1.0f, 1.0f, 1.0f};
  Vec3 add;
  float blendRate = 1.5f;
};

struct Course {
  std::string id;    // "<game>/course/<code>": the same on every player's machine
  std::string name;
  std::vector<Image> textures;   // straight alpha
  std::vector<Image> lightMaps;
  std::vector<CourseMaterial> materials;
  CourseMesh world;
  std::vector<GroundPatch> ground;  // what can be ridden on; `world` is only to look at
  std::vector<SolidShape> solidShapes;
  std::vector<CourseSolid> solids;
  std::vector<CourseFlipbook> flipbooks;
  std::vector<CoursePath> paths;
  std::vector<CourseRail> rails;
  std::vector<CourseMotion> motions;
  std::vector<CourseThing> things;
  std::vector<CourseCable> cables;
  std::vector<CourseCloth> cloths;
  float gusts = 0.3f;  // how much the wind changes from one second to the next, 0 to 1
  std::vector<CourseHalo> halos;
  std::vector<CourseLamp> lamps;
  CourseLampMap lampMap;
  CourseTracks tracks;
  CourseLook look;
  std::vector<CoursePuff> puffs;
  std::vector<CourseEmitter> emitters;
  std::vector<CourseFlare> flares;
  std::vector<CourseSunRay> sunRays;  // by their angles, the first at 0
  std::vector<CourseFlashes> flashes;
  std::vector<CourseGlint> glints;
  std::vector<CourseGlints> glintGroups;
  i32 glint = -1;    // the picture of one
  i32 flake = -1;    // the picture of a snowflake
  CourseMesh sky;    // drawn around the camera, behind everything
  CourseAreas<CourseFog> fog;
  CourseAreas<CourseGlow> glow;
  CourseAreas<CourseTint> tint;
  CourseAreas<CourseSun> sun;
  CourseAreas<CourseSnowfall> snowfall;
  CourseAreas<CourseGlitter> glitter;
  CourseAreas<CourseRiderLight> riderLight;
  CourseAreas<CourseWind> wind;
  std::shared_ptr<const CourseDetails> details;  // may be null
  CourseRoute route;    // the way down; a course without one can be ridden but not raced
  CourseRoute pointsRoute;  // a way of its own for events that go by points (EventKind::Slopestyle), if it has one
  Vec3 start;           // where riders set off
  Vec3 startDirection;  // and which way (unit length)
  struct Start {
    Vec3 place, direction;
  };
  std::vector<Start> starts;  // where each of several does, in the order they take them; empty if the game doesn't say
};

// Whether everything in the course refers to something that exists. Readers check their work with it, and the renderer
// takes only courses that pass.
bool ValidCourse(const Course& course, std::string* error = nullptr);

// How far along the line from `from` to `to` its first triangle is, 0 to 1; 1 if nothing is in the way. Looks at every
// triangle, so it is for once in a while, not for every frame.
float FirstHit(const CourseMesh& mesh, Vec3 from, Vec3 to);

}  // namespace ssx::online
