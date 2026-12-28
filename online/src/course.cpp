#include "ssx/online/course.h"

#include "ssx/core/log.h"
#include "ssx/online/board.h"
#include "ssx/online/content.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::online {

namespace {

template <class T>
bool ValidAreas(const CourseAreas<T>& areas) {
  return areas.values.empty() ||
         (areas.cellSize > 0.0f && areas.cells.size() == static_cast<size_t>(areas.width) * areas.height &&
          std::all_of(areas.cells.begin(), areas.cells.end(), [&](u16 cell) { return cell < areas.values.size(); }));
}

}  // namespace

void SetNormal(CourseVertex& vertex, Vec3 normal) {
  const Vec3 n = Normalised(normal);
  const float parts[3] = {n.x, n.y, n.z};
  for (int i = 0; i < 3; ++i) vertex.normal[i] = static_cast<u8>(std::clamp(parts[i] * 127.5f + 128.0f, 0.0f, 255.0f));
}

bool ValidCourse(const Course& course, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const auto inList = [](i32 index, size_t count) { return index < 0 || static_cast<size_t>(index) < count; };
  for (const CourseMaterial& m : course.materials) {
    if (!inList(m.texture, course.textures.size())) return fail("a material's texture is missing");
    if (!inList(m.reflection, course.textures.size())) return fail("a material's reflection is missing");
    if (!(m.reflectsBy >= 0.0f && m.reflectsBy <= 1.0f)) return fail("a material reflects by no amount");
    if (!inList(m.lightMap, course.lightMaps.size())) return fail("a material's light map is missing");
    if (!inList(m.flipbook, course.flipbooks.size())) return fail("a material's flipbook is missing");
  }
  for (const CourseFlipbook& f : course.flipbooks) {
    const bool found = std::all_of(f.textures.begin(), f.textures.end(),
                                   [&](i32 texture) { return texture >= 0 && inList(texture, course.textures.size()); });
    if (f.textures.empty() || !found || !(f.perSecond >= 0.0f)) return fail("a flipbook's texture is missing");
  }
  const auto picture = [&](i32 texture) { return inList(texture, course.textures.size()); };
  for (const CourseHalo& h : course.halos) {
    if (!picture(h.texture) || !inList(h.motion, course.motions.size())) return fail("a halo's texture or motion is missing");
    if (!(h.strength < 100.0f)) return fail("a halo is damaged");  // it is drawn once for each 1 of it
  }
  for (const CourseLamp& l : course.lamps) {
    if (!(l.reach > 0.0f && l.reach < 1e4f) || !(l.strength >= 0.0f && l.strength < 1e6f) || !(std::abs(l.place.x) + std::abs(l.place.y) + std::abs(l.place.z) < 1e6f) ||
        !(Length(l.direction) < 2.0f) || !(Length(l.colour) < 1e5f)) {  // the games' brightest are over 1000
      return fail("a lamp is damaged");
    }
  }
  if (const CourseLampMap& m = course.lampMap; m.size != 0.0f) {
    constexpr u32 kMost = 1u << 14;  // squares along a side
    if (!(m.size > 0.0f) || !std::isfinite(m.size) || !std::isfinite(m.corner.x) || !std::isfinite(m.corner.y) || m.across == 0 || m.down == 0 || m.across > kMost || m.down > kMost ||
        m.first.size() != size_t{m.across} * m.down + 1 || m.first.back() != m.lamps.size() || !std::is_sorted(m.first.begin(), m.first.end()) ||
        !std::all_of(m.lamps.begin(), m.lamps.end(), [&](u32 lamp) { return lamp < course.lamps.size(); })) {
      return fail("the map of its lamps is damaged");
    }
  }
  for (const CoursePuff& p : course.puffs) {
    if (!picture(p.texture)) return fail("a cloud's texture is missing");
  }
  for (const CourseFlare& f : course.flares) {
    if (!picture(f.texture)) return fail("a flare's texture is missing");
  }
  for (const CourseEmitter& e : course.emitters) {
    constexpr u32 kMost = 4096;  // far beyond any game's; a damaged file can ask for anything
    if (!std::all_of(e.textures.begin(), e.textures.end(), picture)) return fail("an emitter's texture is missing");
    if (e.count > kMost || e.trail > kMost || !(e.pace > 0.0f) || !(e.texturesPerSecond >= 0.0f)) return fail("an emitter is damaged");
  }
  for (const CourseFlashes& f : course.flashes) {
    if (!picture(f.texture) || !(f.pause > 0.0f)) return fail("a crowd's flashes are damaged");
  }
  for (const CourseGlints& g : course.glintGroups) {
    if (g.first > course.glints.size() || g.count > course.glints.size() - g.first) return fail("the snow's glints are damaged");
  }
  if (!picture(course.glint)) return fail("the glints' texture is missing");
  if (!picture(course.flake)) return fail("the snow's texture is missing");
  for (size_t i = 0; i < course.motions.size(); ++i) {
    const CourseMotion& m = course.motions[i];
    if (!inList(m.parent, i)) return fail("something moves with what comes after it");
    if (!inList(m.path, course.paths.size())) return fail("a motion's path is missing");
  }
  for (const CourseMesh* mesh : {&course.world, &course.sky}) {
    for (const CoursePart& part : mesh->parts) {
      if (!inList(part.thing, course.things.size()) || (part.thing >= 0 && part.piece >= course.things[static_cast<size_t>(part.thing)].pieces.size())) return fail("a part's thing is missing");
    }
  }
  for (const GroundPatch& patch : course.ground) {
    constexpr float kFar = 1e5f;  // metres
    const auto near = [](Vec3 c) { return std::abs(c.x) < kFar && std::abs(c.y) < kFar && std::abs(c.z) < kFar; };
    if (patch.kind >= GroundKind::Count || !std::all_of(patch.c.begin(), patch.c.end(), near)) return fail("the ground is damaged");
    // Control points a long way apart: a patch over half the mountain, with its every square to keep.
    if (Length(patch.c[0]) + Length(patch.c[3]) + Length(patch.c[12]) > 3e4f) return fail("a piece of the ground is too large");
  }
  for (const SolidShape& shape : course.solidShapes) {
    for (const auto& face : shape.faces) {
      if (std::any_of(face.begin(), face.end(), [&](u32 i) { return i >= shape.points.size(); })) return fail("a solid thing's corner is missing");
    }
    // Further than anything reaches: it would be in the way everywhere.
    if (!(Length(shape.high - shape.low) < 3e4f)) return fail("a solid thing is too large");
  }
  for (const CourseSolid& solid : course.solids) {
    if (solid.shape >= course.solidShapes.size() || solid.kind >= GroundKind::Count) return fail("a solid thing has no shape");
    if (!inList(solid.thing, course.things.size()) || (solid.thing >= 0 && !course.things[static_cast<size_t>(solid.thing)].pieces.empty() && solid.piece >= course.things[static_cast<size_t>(solid.thing)].pieces.size())) return fail("a solid thing belongs to nothing");
    if (!inList(solid.motion, course.motions.size())) return fail("a solid thing's motion is missing");
    const Placement& p = solid.place;
    if (!(std::abs(p.offset.x) + std::abs(p.offset.y) + std::abs(p.offset.z) < 1e6f) || !(solid.size > 0.0f && solid.size < 1e3f) ||
        !(Length(p.x) + Length(p.y) + Length(p.z) < 4.0f)) {
      return fail("a solid thing is out of place");
    }
  }
  for (const CoursePath& path : course.paths) {
    if (path.pieces.empty() || !(path.length > 0.0f)) return fail("a path goes nowhere");
  }
  for (const CourseRail& rail : course.rails) {
    if (rail.path < 0 || !inList(rail.path, course.paths.size()) || rail.kind >= GroundKind::Count) return fail("a rail has no path");
  }
  for (const CourseCable& cable : course.cables) {
    if (cable.path < 0 || !inList(cable.path, course.paths.size()) || cable.material >= course.materials.size()) return fail("a cable's path or material is missing");
  }
  for (const CourseCloth& cloth : course.cloths) {
    if (cloth.material >= course.materials.size()) return fail("a cloth's material is missing");
  }
  const auto validImages = [](const std::vector<Image>& images) {
    return std::all_of(images.begin(), images.end(), [](const Image& i) {
      return !i.Empty() && i.rgba.size() == static_cast<size_t>(i.width) * i.height * 4;
    });
  };
  if (!validImages(course.textures) || !validImages(course.lightMaps)) return fail("a texture has no picture");
  for (const CourseMesh* mesh : {&course.world, &course.sky}) {
    for (const CoursePart& part : mesh->parts) {
      if (part.material >= course.materials.size()) return fail("a part's material is missing");
      if (part.indexCount % 3 != 0 || part.firstIndex > mesh->indices.size() ||
          part.indexCount > mesh->indices.size() - part.firstIndex) {
        return fail("a part runs past its mesh");
      }
      if (!inList(part.motion, course.motions.size())) return fail("a part's motion is missing");
    }
    for (const u32 index : mesh->indices) {
      if (index >= mesh->vertices.size()) return fail("a triangle's corner is missing");
    }
  }
  if (!ValidAreas(course.fog) || !ValidAreas(course.glow) || !ValidAreas(course.tint) || !ValidAreas(course.sun) ||
      !ValidAreas(course.snowfall) || !ValidAreas(course.glitter) || !ValidAreas(course.riderLight) || !ValidAreas(course.wind))
    return fail("a map of the course's areas is damaged");
  for (const CourseSun& s : course.sun.values) {
    if (!picture(s.texture) || !picture(s.rayTexture)) return fail("the sun's texture is missing");
  }
  for (const CourseSunRay& r : course.sunRays) {
    if (!std::isfinite(r.angle) || !std::isfinite(r.strength)) return fail("the sun's rays are damaged");
  }
  if (!std::is_sorted(course.sunRays.begin(), course.sunRays.end(), [](const CourseSunRay& a, const CourseSunRay& b) { return a.angle < b.angle; })) return fail("the sun's rays are out of order");
  for (const CourseSnowfall& s : course.snowfall.values) {
    if (!(s.reach >= 0.0f && s.reach < 1e3f) || !std::isfinite(s.flakes)) return fail("the falling snow is damaged");
  }
  for (const CourseFog& f : course.fog.values) {
    if (!(f.nearDistance > 0.0f) || !(f.farDistance > f.nearDistance)) return fail("a fog has no depth");
  }
  if (!ValidRoute(course.route) || !ValidRoute(course.pointsRoute)) return fail("the way down is broken");
  return true;
}

// Ravi Ramamoorthi and Pat Hanrahan, An Efficient Representation for Irradiance Environment Maps (2001): the light's first
// nine spherical harmonics, as what dull surfaces do to them, worked out for the terms At adds up.
void LightAround::Add(Vec3 from, Vec3 colour) {
  constexpr float kEven = 0.886227f * 0.282095f, kLinear = 1.023328f * 0.488603f, kProducts = 0.858086f * 1.092548f;
  constexpr float kUp = 0.315392f, kAcross = 0.429043f * 0.546274f;
  const float up = kUp * (3.0f * from.z * from.z - 1.0f), across = kAcross * (from.x * from.x - from.y * from.y);
  const float add[10] = {kEven - 0.247708f * up, across, -across, 0.743125f * up, kProducts * from.x * from.y, kProducts * from.x * from.z,
                         kProducts * from.y * from.z, kLinear * from.x, kLinear * from.y, kLinear * from.z};
  for (size_t i = 0; i < terms.size(); ++i) terms[i] = terms[i] + colour * add[i];
}

std::span<const u32> CourseLampMap::At(Vec3 place) const {
  if (!(size > 0.0f) || across == 0 || down == 0) return {};
  const auto square = [&](float along, u32 count) { return static_cast<size_t>(std::clamp(std::floor(along / size), 0.0f, static_cast<float>(count - 1))); };
  if (!std::isfinite(place.x) || !std::isfinite(place.y)) return {};
  const size_t at = square(place.y - corner.y, down) * across + square(place.x - corner.x, across);
  return std::span<const u32>(lamps).subspan(first[at], first[at + 1] - first[at]);
}

float LampAt(const CourseLamp& lamp, Vec3 place, Vec3& towards) {
  const Vec3 way = lamp.place - place;
  if (Dot(way, way) > lamp.reach * lamp.reach) return 0.0f;  // most of a course's hundreds are too far away
  const float distance = Length(way);
  towards = distance > 1e-4f ? way * (1.0f / distance) : Vec3{0, 0, 1};
  const auto power = [](float v, u8 n) {
    float p = 1.0f;
    for (u8 i = 0; i < n; ++i) p *= v;
    return p;
  };
  float strength = lamp.strength * power(1.0f / std::max(distance, 1.0f), lamp.falloff);
  if (distance > lamp.fadesFrom && lamp.reach > lamp.fadesFrom) strength *= (lamp.reach - distance) / (lamp.reach - lamp.fadesFrom);
  if (Length(lamp.direction) > 0.5f) {
    const float facing = -Dot(towards, lamp.direction);
    if (facing < lamp.outer) return 0.0f;
    if (lamp.narrows > 0.0f) strength *= std::max(facing, 0.0f) / std::max(lamp.narrows + (1.0f - lamp.narrows) * facing, 1e-3f);
    if (facing >= lamp.inner) strength *= power(facing, lamp.narrowing);
    else strength *= power(lamp.inner, lamp.narrowing) * (facing - lamp.outer) / (lamp.inner - lamp.outer);
  }
  return std::max(strength, 0.0f);
}

float FirstHit(const CourseMesh& mesh, Vec3 from, Vec3 to) {
  // Moeller and Trumbore's test, from both sides.
  const Vec3 line = to - from;
  float first = 1.0f;
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
    const Vec3 a = mesh.vertices[mesh.indices[i]].position;
    const Vec3 ab = mesh.vertices[mesh.indices[i + 1]].position - a, ac = mesh.vertices[mesh.indices[i + 2]].position - a;
    const Vec3 p = Cross(line, ac);
    const float det = Dot(ab, p);
    if (std::abs(det) < 1e-8f) continue;
    const Vec3 s = from - a, q = Cross(s, ab);
    const float u = Dot(s, p) / det, v = Dot(line, q) / det, t = Dot(ac, q) / det;
    if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && t >= 0.0f && t < first) first = t;
  }
  return first;
}

std::unique_ptr<Standing> LoadStanding(const Content& content, std::string_view id, std::string_view outfit, Character& out, std::string* error) {
  return content.LoadCharacter(id, outfit, out, error) ? StandUp(content, out, error) : nullptr;
}

std::unique_ptr<Standing> StandUp(const Content& content, Character& character, std::string* error) {
  std::unique_ptr<Standing> standing = content.Stand(character, error);
  if (const std::shared_ptr<const Figure> finer = standing ? standing->Finer() : nullptr) character.figure = *finer;
  RideOtherBoard(content, character);
  return standing;
}

void RideOtherBoard(const Content& content, Character& character) {
  const std::string_view id = character.otherBoard, game = ContentGame(id);
  if (game.empty()) return;
  const auto from = std::find_if(content.BoardGames().begin(), content.BoardGames().end(), [&](const BoardGame& g) { return g.content && game == g.content->GameId(); });
  const auto bone = std::find_if(character.anatomy.bones.begin(), character.anatomy.bones.end(), [](const Anatomy::Bone& b) { return b.part == BodyPart::Board; });
  if (from == content.BoardGames().end() || bone == character.anatomy.bones.end()) return;
  Figure board;
  if (std::string why; !from->content->LoadRiderBoard(id.substr(game.size() + 1), board, &why)) return log::Warn("{} can't ride {}: {}", character.id, id, why);
  Repaint(board, from->content->PaintWhite(), content.PaintWhite());
  if (character.anatomy.goofy) TurnBoard(board);
  const size_t on = static_cast<size_t>(bone - character.anatomy.bones.begin());
  StandOnBoard(character.figure, on, board);
  for (Figure& figure : character.simpler) StandOnBoard(figure, on, board);
}

std::string_view ContentGame(std::string_view id) {
  const size_t slash = id.find('/');
  return slash == std::string_view::npos ? std::string_view{} : id.substr(0, slash);
}

}  // namespace ssx::online
