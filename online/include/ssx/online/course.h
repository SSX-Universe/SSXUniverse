#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/core/types.h"
#include "ssx/online/vec3.h"

#include <string>
#include <vector>

// A course in SSX Online's own terms: metres, z up, nothing of the game it came from (docs/adr/0006). A game's content
// reader (content.h) fills one in from the player's install; the engine draws and, later, rides it.
//
// So far it holds what drawing needs. Rails, paths, surfaces and resets join it with the style of play that uses them.
namespace ssx::online {

// The value that stands for 1.0 in a baked colour (a vertex's, or a light map's alpha), which can brighten to almost 2.
inline constexpr u8 kLightOne = 128;

struct CourseVertex {
  Vec3 position;
  Vec2 uv;
  Vec2 lightUv;                                             // in the material's light map
  u8 colour[4] = {kLightOne, kLightOne, kLightOne, kLightOne};  // r, g, b, a: baked light, kLightOne = 1.0
};

enum class CourseBlend : u8 {
  Opaque,
  Cutout,  // blended at its edges, but still hides what is behind it (fences, branches)
  Alpha,   // over what is behind it
  Add,     // light on top of what is behind it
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
  friend bool operator==(const CourseMaterial&, const CourseMaterial&) = default;
};

// Triangles of one material. Both sides are drawn.
struct CoursePart {
  u32 material = 0;
  u32 firstIndex = 0;
  u32 indexCount = 0;
  Vec3 centre;  // what see-through parts are sorted by
};

struct CourseMesh {
  std::vector<CourseVertex> vertices;
  std::vector<u32> indices;
  std::vector<CoursePart> parts;
};

// Haze that thickens with distance. Nothing at `nearDistance`; thickest from `farDistance` on.
struct CourseFog {
  Vec3 colour;            // r, g, b, 0 to 1
  float nearDistance = 1.0f;
  float farDistance = 1000.0f;
  float density = 0.0f;   // at the far distance, exp(-density) of the picture is left
};

// Which haze applies where, as a grid over the course seen from above. Outside it, the nearest cell counts.
struct CourseFogMap {
  std::vector<CourseFog> fogs;  // empty: no haze anywhere
  float originX = 0.0f, originY = 0.0f;
  float cellSize = 1.0f;
  u32 width = 0, height = 0;
  std::vector<u8> cells;        // width * height indices into `fogs`, rows along x

  const CourseFog* At(Vec3 position) const;
};

struct Course {
  std::string id;    // "<game>/course/<code>": the same on every player's machine
  std::string name;
  std::vector<Image> textures;   // straight alpha
  std::vector<Image> lightMaps;
  std::vector<CourseMaterial> materials;
  CourseMesh world;
  CourseMesh sky;    // drawn around the camera, behind everything
  CourseFogMap fog;
  Vec3 start;           // where riders set off
  Vec3 startDirection;  // and which way (unit length)
};

// Whether everything in the course refers to something that exists. Readers check their work with it, and the renderer
// takes only courses that pass.
bool ValidCourse(const Course& course, std::string* error = nullptr);

// How far along the line from `from` to `to` its first triangle is, 0 to 1; 1 if nothing is in the way. Looks at every
// triangle, so it is for once in a while, not for every frame.
float FirstHit(const CourseMesh& mesh, Vec3 from, Vec3 to);

}  // namespace ssx::online
