#include "ssx/core/same_math.h"
#include "rider_model.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/online/bytes.h"
#include "ssx/online/course_build.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <string_view>
#include <utility>

namespace ssx::online::tricky {
namespace {

using online::BodyPart;
using online::Bytes;
using online::Placement;
using online::Vec3;

constexpr float kMetres = 0.01f;
constexpr u32 kFirstMatrix = 0x0E;                     // cPS2GraphicsMan::sendMatrices
constexpr u32 kMovesAt = 182;                          // where a morph target's moves are unpacked (the port's kMorphUploadBase)
constexpr float kMoves = 2560.0f / 32768.0f * kMetres; // DrawCharModel
constexpr size_t kModelHeader = 0x50, kJoint = 0x54, kNames = 32, kSpot = 16;
constexpr size_t kMostJoints = 22, kMostShapes = 30;   // cBoarderSkeleton
constexpr size_t kMostVertices = size_t{1} << 20;      // far beyond any rider: a damaged file could go round in circles

struct Part {
  std::span<const u8> data;
  size_t joints = 0, materials = 0, blocks = 0, blends = 0;
  size_t spots = 0, spotCount = 0;
  size_t jointCount = 0, materialCount = 0, blockCount = 0, blendCount = 0, morphCount = 0, nameCount = 0;
  size_t firstBone = 0, firstShape = 0;
};

std::string Name(const Bytes& d, size_t at, size_t most) {
  std::string name;
  for (size_t i = 0; i < most && d.U8(at + i) != 0; ++i) name.push_back(static_cast<char>(d.U8(at + i)));
  return name;
}

bool Same(std::string_view a, std::string_view b) {
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// Picks a model out of its file (tMdfModelHeader).
bool ReadPart(std::span<const u8> file, std::string_view name, u8& id, Part& out) {
  const Bytes d(file);
  const size_t count = d.U16(4), headers = d.U16(6), body = d.U32(8);
  if (!d.Has(headers, count * kModelHeader)) return false;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = headers + i * kModelHeader;
    if (!Same(Name(d, at, 16), name)) continue;
    const size_t from = body + size_t{d.U32(at + 0x10)}, size = d.U32(at + 0x14);
    if (!d.Has(from, size)) return false;
    out.data = file.subspan(from, size);
    out.joints = d.U32(at + 0x18), out.materials = d.U32(at + 0x20), out.blocks = d.U32(at + 0x2C), out.blends = d.U32(at + 0x30);
    out.blendCount = d.U16(at + 0x3C), out.blockCount = d.U16(at + 0x3E), out.materialCount = d.U16(at + 0x40);
    out.jointCount = d.U16(at + 0x42), out.nameCount = d.U16(at + 0x44), out.spots = d.U32(at + 0x1C), out.spotCount = d.U16(at + 0x46), out.morphCount = d.U16(at + 0x48);
    id = d.U8(at + 0x4A);
    const Bytes own(out.data);
    return own.Has(0, out.nameCount * kNames) && own.Has(out.joints, out.jointCount * kJoint) && own.Has(out.materials, out.materialCount * 20) &&
           own.Has(out.blocks, out.blockCount * 8) && own.Has(out.blends, out.blendCount * 12) && own.Has(out.spots, out.spotCount * kSpot);
  }
  return false;
}

Placement Inverse(const Placement& p) {
  Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

// The joints of a body, by the game's names for them.
constexpr std::pair<std::string_view, BodyPart> kBodyParts[] = {
    {"hips", BodyPart::Hips},           {"lower_back", BodyPart::LowerBack}, {"upper_back", BodyPart::Chest},     {"neck", BodyPart::Neck},
    {"head", BodyPart::Head},           {"l_clav", BodyPart::LeftCollar},    {"l_bicep", BodyPart::LeftUpperArm}, {"l_forearm", BodyPart::LeftForearm},
    {"l_hand", BodyPart::LeftHand},     {"r_clav", BodyPart::RightCollar},   {"r_bicep", BodyPart::RightUpperArm}, {"r_forearm", BodyPart::RightForearm},
    {"r_hand", BodyPart::RightHand},    {"l_thigh", BodyPart::LeftThigh},    {"l_calf", BodyPart::LeftCalf},      {"l_foot", BodyPart::LeftFoot},
    {"r_thigh", BodyPart::RightThigh},  {"r_calf", BodyPart::RightCalf},     {"r_foot", BodyPart::RightFoot},     {"board", BodyPart::Board}};
constexpr u8 kBody = 0, kBoard = 1;  // tModelPartId

// The game finds what is reflected by the direction a surface faces, straight: the picture's edge for all that faces away to
// the left or down, or, where it repeats, the picture once more. The engine has the middle of the picture for what faces the
// eye. This makes the engine's picture out of the game's.
Image Surroundings(const Image& from, bool repeats) {
  Image out{from.width * 2, from.height * 2, {}};
  out.rgba.resize(size_t{out.width} * out.height * 4);
  for (u32 y = 0; y < out.height; ++y) {
    // The engine's go down as directions go up.
    const i32 up = static_cast<i32>(from.height) - 1 - static_cast<i32>(y), v = up >= 0 ? up : repeats ? up + static_cast<i32>(from.height) : 0;
    for (u32 x = 0; x < out.width; ++x) {
      const i32 right = static_cast<i32>(x) - static_cast<i32>(from.width), u = right >= 0 ? right : repeats ? right + static_cast<i32>(from.width) : 0;
      std::copy_n(&from.rgba[(static_cast<size_t>(v) * from.width + static_cast<size_t>(u)) * 4], 4, &out.rgba[(size_t{y} * out.width + x) * 4]);
    }
  }
  return out;
}

// A morph target's moves for the vertices from `first` on (the port's read_morph_target).
void ReadShape(const Bytes& d, size_t at, size_t end, u32 first, u32 vertices, online::FigureShape& out) {
  for (size_t p = at + 8; p + 4 <= end; p += 4) {
    const u32 code = d.U32(p), command = code >> 24 & 0x7F;
    if (command < 0x60 || (code & 0x3FF) != kMovesAt) continue;
    const u32 parts = (command >> 2 & 3) + 1, bytes = 4u >> (command & 3), count = (code >> 16 & 0xFF) != 0 ? code >> 16 & 0xFF : 256;
    if (parts < 3 || (command & 3) == 3) return;
    const auto read = [&](size_t from) { return bytes == 4 ? d.I32(from) : bytes == 2 ? d.I16(from) : i32{static_cast<i8>(d.U8(from))}; };
    size_t from = p + 4;
    for (u32 i = 0; i < std::min(count, vertices) && from + parts * bytes <= end; ++i, from += parts * bytes) {
      const Vec3 by{static_cast<float>(read(from)), static_cast<float>(read(from + bytes)), static_cast<float>(read(from + bytes * 2))};
      if (by != Vec3{}) out.shifts.push_back({first + i, by * kMoves});
    }
    return;
  }
}

}  // namespace

// Its rows are what the joint's own axes are there.
Placement JointPlace(Vec3 at, Vec3 angles) {
  const float sx = ssx::same::Sin(angles.x), cx = ssx::same::Cos(angles.x), sy = ssx::same::Sin(angles.y), cy = ssx::same::Cos(angles.y), sz = ssx::same::Sin(angles.z), cz = ssx::same::Cos(angles.z);
  return {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy}, {sx * sz - cx * sy * cz, cx * sz * sy + sx * cz, cx * cy}, at * kMetres};
}

bool BuildRider(std::span<const ModelFile> models, std::span<const games::common::ShapeImage> textures, const Shine& shine, online::Character& out, RiderJoints& joints, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  std::array<std::map<u8, Part>, 3> levels;  // by the parts' numbers
  for (const ModelFile& file : models) {
    for (size_t level = 0; level < levels.size(); ++level) {
      for (const std::string& name : file.names[level]) {
        Part part;
        u8 id = 0;
        if (ReadPart(file.data, name, id, part)) levels[level][id] = part;
        else log::Warn("SSX Tricky: a rider's model {} can't be read", name);
      }
    }
  }

  // The bones of the parts seen from near: the body's, then those of what hangs on them.
  out.figure = {}, out.simpler.clear(), out.anatomy.bones.clear();
  std::vector<Placement> rests;
  for (auto& [id, part] : levels[0]) {
    const Bytes d(part.data);
    part.firstBone = rests.size();
    part.firstShape = joints.shapes;
    RiderJoints::Part& kept = joints.parts.emplace_back(RiderJoints::Part{.id = id, .firstBone = part.firstBone, .firstShape = part.firstShape});
    if (part.jointCount > kMostJoints) return fail("a part has too many joints");
    // The game lets a part have either.
    if (part.jointCount == 0) kept.shapes = std::min(part.morphCount, kMostShapes), joints.shapes += kept.shapes;
    for (size_t s = 0; s < part.spotCount; ++s) {
      const RiderJoints::Spot spot{d.V3(part.spots + s * kSpot), d.I32(part.spots + s * kSpot + 12)};
      if (spot.joint < 0 || static_cast<size_t>(spot.joint) >= std::max<size_t>(part.jointCount, 1)) return fail("a place on a part belongs to nothing");
      kept.spots.push_back(spot);
    }
    for (size_t j = 0; j < part.jointCount; ++j) {
      const size_t joint = part.joints + j * kJoint;
      const i32 on = d.I16(joint + 16), parent = d.I16(joint + 18);
      const std::string name = Name(d, joint, 16);
      online::Anatomy::Bone bone;
      if (id == kBody || id == kBoard) {
        const auto known = std::find_if(std::begin(kBodyParts), std::end(kBodyParts), [&](const auto& k) { return k.first == name; });
        if (known != std::end(kBodyParts)) bone.part = known->second;
      }
      Placement rest = JointPlace(d.V3(joint + 24), d.V3(joint + 36));
      if (parent >= 0) {
        const auto of = levels[0].find(static_cast<u8>(on));
        if (of == levels[0].end() || of->first > id || static_cast<size_t>(parent) >= of->second.jointCount) return fail("a joint hangs from nothing");
        const size_t from = of->second.firstBone + static_cast<size_t>(parent);
        if (from >= rests.size()) return fail("a joint hangs from a later one");
        bone.parent = static_cast<i32>(from);
        rest = online::Combine(rest, rests[from]);
      }
      rests.push_back(rest);
      out.figure.intoBones.push_back(Inverse(rest));
      if (bone.part == BodyPart::Head) joints.head = rests.size() - 1;
      if (bone.part == BodyPart::Board) joints.board = rests.size() - 1;
      out.anatomy.bones.push_back(bone);
      kept.parents.push_back(bone.parent);
      std::copy_n(part.data.begin() + static_cast<ptrdiff_t>(joint), RiderJoints::kJointBytes, kept.joints.emplace_back().begin());
      if (const i32 mirror = d.I16(joint + 22); mirror < 0 || static_cast<size_t>(mirror) >= part.jointCount) return fail("a joint has no other side");
    }
  }
  if (rests.empty() || rests.size() > 255) return fail("no bones, or too many");
  joints.bones = rests.size();
  for (size_t level = 1; level < levels.size(); ++level) {
    for (auto& [id, part] : levels[level]) {
      const auto finest = levels[0].find(id);
      part.firstBone = finest != levels[0].end() ? finest->second.firstBone : 0;
      part.firstShape = finest != levels[0].end() ? finest->second.firstShape : 0;
    }
  }

  const auto skin = [&](const std::map<u8, Part>& parts, online::Figure& figure) {
    std::map<std::string, i32> used;
    const auto add = [&](const std::string& key, const games::common::ShapeImage* shape, const auto& make) {
      const auto [found, added] = used.try_emplace(key, -1);
      if (added && shape && !shape->image.Empty()) {
        figure.textures.push_back(make(*shape));
        found->second = static_cast<i32>(figure.textures.size() - 1);
      }
      return found->second;
    };
    const auto find = [](std::span<const games::common::ShapeImage> in, std::string_view name) -> const games::common::ShapeImage* {
      const auto found = std::find_if(in.begin(), in.end(), [&](const games::common::ShapeImage& s) { return s.shortName == name || s.longName == name; });
      return found != in.end() ? &*found : nullptr;
    };
    const auto texture = [&](const std::string& name) {
      return add(name, find(textures, name), [](const games::common::ShapeImage& s) {
        Image image = s.image;
        if (s.storedAlpha) online::WidenAlpha(image);
        return image;
      });
    };
    // Which bone of the figure a weight is for: a part that is only there from farther away has none of its own.
    const auto boneOf = [&](u8 partId, u8 joint) -> size_t {
      const auto of = levels[0].find(partId);
      return of != levels[0].end() && joint < of->second.jointCount ? of->second.firstBone + joint : 0;
    };

    for (const auto& [id, part] : parts) {
      const Bytes d(part.data);
      figure.shapes.resize(joints.shapes);
      const size_t shapes = part.jointCount == 0 ? std::min(part.morphCount, joints.shapes - std::min(joints.shapes, part.firstShape)) : 0;
      size_t block = 0;
      for (size_t m = 0; m < part.materialCount; ++m) {
        const size_t material = part.materials + m * 20, record = std::min<size_t>(d.U32(material + 4), part.nameCount) * kNames;
        const u32 flags = d.U32(material), tracks = d.U32(material + 12);
        const std::string name = Name(d, record, 4);
        // Boots have a picture with holes, drawn after the rest (cBoarderModelPart::resolveTextures).
        online::FigurePart drawn{.texture = texture(name), .seeThrough = name.starts_with("boot"), .underfoot = id == kBoard, .shinesByAlpha = false, .shineBy = 0.0f,
                                 .firstIndex = static_cast<u32>(figure.indices.size())};
        // What they reflect (cPS2GraphicsMan::DrawCharModel), added by a strength of the material's own: its fourth name is
        // for the course's highlights, the fifth for its surroundings.
        if (shine.all) {
          constexpr float kAll = 33.0f / 128.0f;
          drawn.shine = add("all over", shine.all, [](const games::common::ShapeImage& s) { return Surroundings(s.image, true); });
          drawn.shineBy = kAll;
        } else if (const bool highlights = d.U8(record + 12) != 0; highlights || d.U8(record + 16) != 0) {
          const float strength = std::abs(d.F32(record + 20));
          drawn.shine = add(highlights ? "highlights" : "surroundings", find(shine.maps, highlights ? "fends" : "fende"), [](const games::common::ShapeImage& s) { return Surroundings(s.image, false); });
          drawn.shineBy = std::isfinite(strength) ? std::trunc(std::min(strength, 1.0f) * 127.0f) / 128.0f : 0.0f;
        }
        for (u32 t = 0; t < tracks && block < part.blockCount; ++t, ++block) {
          const size_t track = size_t{d.U32(material + 16)} + size_t{t} * 8, matrices = part.blocks + block * 8;
          const u32 keys = (flags & 1) != 0 ? std::min(d.U32(track + 4), 1u) : (flags & 0x100) != 0 ? d.U32(track + 4) : 0;
          for (u32 k = 0; k < keys && figure.vertices.size() < kMostVertices && d.Has(size_t{d.U32(track)} + size_t{k} * 12, 12); ++k) {
            const size_t key = size_t{d.U32(track)} + size_t{k} * 12, chain = d.U32(key);
            const std::vector<games::common::SkinBatch> batches = games::common::ReadSkinPackets(part.data, chain, kFirstMatrix);
            if (batches.size() == 1 && (flags & 1) == 0) {  // a face's moves, one target after another
              const size_t size = d.U32(key + 8);
              size_t target = chain + size_t{d.U32(key + 4)};
              for (size_t s = 0; s < shapes && size > 0 && d.Has(target, size); ++s, target += size) {
                ReadShape(d, target, target + size, static_cast<u32>(figure.vertices.size()), static_cast<u32>(batches[0].vertices.size()), figure.shapes[part.firstShape + s]);
              }
            }
            for (const games::common::SkinBatch& batch : batches) {
              const u32 first = static_cast<u32>(figure.vertices.size());
              for (const games::common::SkinBatch::Vertex& v : batch.vertices) {
                online::FigureVertex to{.position = Vec3{v.position[0], v.position[1], v.position[2]} * kMetres, .normal = {v.normal[0], v.normal[1], v.normal[2]}, .uv = {v.uv[0], v.uv[1]}};
                const u32 blend = v.matrix < d.U32(matrices) ? d.U32(size_t{d.U32(matrices + 4)} + size_t{v.matrix} * 4) : 0;
                const size_t weights = part.blends + size_t{blend} * 12;
                std::vector<std::pair<float, u8>> pulls;
                for (size_t i = 0; blend < part.blendCount && i < std::min<size_t>(d.U32(weights), 16); ++i) {
                  const size_t w = size_t{d.U32(weights + 4)} + i * 4;
                  const float weight = static_cast<float>(d.I16(w));
                  if (weight > 0.0f) pulls.emplace_back(weight, static_cast<u8>(boneOf(d.U8(w + 3), d.U8(w + 2))));
                }
                std::stable_sort(pulls.begin(), pulls.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                pulls.resize(std::min<size_t>(pulls.size(), 3));
                float sum = 0.0f;
                for (const auto& [weight, bone] : pulls) sum += weight;
                for (size_t i = 0; i < pulls.size(); ++i) to.shares[i] = pulls[i].first / sum, to.bones[i] = pulls[i].second;
                figure.vertices.push_back(to);
              }
              size_t start = 0;
              for (const u32 length : batch.strips) {
                if (length > batch.vertices.size() - start) break;
                for (u32 i = 2; i < length; ++i) {
                  for (const u32 corner : {i - 2, i - 1, i}) figure.indices.push_back(first + static_cast<u32>(start) + corner);
                }
                start += length;
              }
            }
          }
        }
        drawn.indexCount = static_cast<u32>(figure.indices.size()) - drawn.firstIndex;
        if (drawn.indexCount > 0) figure.parts.push_back(drawn);
      }
    }
  };
  skin(levels[0], out.figure);
  for (size_t level = 1; level < levels.size(); ++level) {
    online::Figure figure{.intoBones = out.figure.intoBones};
    skin(levels[level], figure);
    if (figure.vertices.empty()) break;
    figure.shapes.resize(out.figure.shapes.size());
    out.simpler.push_back(std::move(figure));
  }
  log::Detail("SSX Tricky: a rider of {} parts, {} bones and {} vertices, {} and {} farther away", out.figure.parts.size(), rests.size(), out.figure.vertices.size(),
             !out.simpler.empty() ? out.simpler[0].vertices.size() : 0, out.simpler.size() > 1 ? out.simpler[1].vertices.size() : 0);
  if (!online::ValidFigure(out.figure, error) || !std::all_of(out.simpler.begin(), out.simpler.end(), [&](const online::Figure& f) { return online::ValidFigure(f, error); })) return false;
  return online::ValidAnatomy(out.anatomy, out.figure, error);
}

}  // namespace ssx::online::tricky
