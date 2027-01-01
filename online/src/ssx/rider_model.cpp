#include "ssx/core/same_math.h"
#include "rider_model.h"

#include "ssx/core/log.h"
#include "ssx/online/bytes.h"
#include "ssx/online/course_build.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <string_view>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

using online::BodyPart;
using online::Bytes;
using online::Placement;
using online::Vec3;

constexpr float kMetres = 0.01f;
constexpr size_t kModelHeader = 0x40, kBone = 0x20, kName = 16, kSpot = 16, kMaterial = 28;  // tMdfModelHeader and what it counts
constexpr u32 kRigid = 1, kSkinned = 2;                                                    // tMdfMaterialFlags
constexpr size_t kMostBones = 22, kMostBorrowed = 3;                                       // tBlendedPose, BlendedMatrices
constexpr size_t kMostVertices = size_t{1} << 20;                                          // far beyond any rider

struct Model {
  std::span<const u8> data;
  u8 id = 0;
  size_t bones = 0, spots = 0, materials = 0;
  size_t boneCount = 0, spotCount = 0, materialCount = 0, nameCount = 0;
  std::vector<i32> borrowed;  // the rider's matrices that it takes besides its own
};

std::string Name(const Bytes& d, size_t at) {
  std::string name;
  for (size_t i = 0; i < kName && d.U8(at + i) != 0; ++i) name.push_back(static_cast<char>(d.U8(at + i)));
  return name;
}

// The game compares no more of a name than fits (cMdfArchive::loadModel).
bool Same(std::string_view a, std::string_view b) {
  a = a.substr(0, kName - 1), b = b.substr(0, kName - 1);
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// Picks a model out of its file.
bool ReadModel(std::span<const u8> file, std::string_view name, Model& out) {
  const Bytes d(file);
  const size_t count = d.U16(4), headers = d.U16(6), body = d.U32(8);
  if (!d.Has(headers, count * kModelHeader)) return false;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = headers + i * kModelHeader;
    if (!Same(Name(d, at), name)) continue;
    const size_t from = body + size_t{d.U32(at + 0x10)}, size = d.U32(at + 0x14);
    if (!d.Has(from, size)) return false;
    out.data = file.subspan(from, size);
    out.bones = d.U32(at + 0x18), out.spots = d.U32(at + 0x1C), out.materials = d.U32(at + 0x20);
    out.materialCount = d.U16(at + 0x28), out.boneCount = d.U16(at + 0x2A), out.id = d.U8(at + 0x2C), out.nameCount = d.U8(at + 0x2E), out.spotCount = d.U8(at + 0x2F);
    const u32 borrowed = d.U32(at + 0x30);
    if (borrowed > kMostBorrowed || out.boneCount > kMostBones) return false;
    out.borrowed.clear();
    for (size_t b = 0; b < borrowed; ++b) out.borrowed.push_back(d.I16(at + 0x34 + b * 4 + 2));
    const Bytes own(out.data);
    return own.Has(0, out.nameCount * kName) && own.Has(out.bones, out.boneCount * kBone) && own.Has(out.spots, out.spotCount * kSpot) && own.Has(out.materials, out.materialCount * kMaterial);
  }
  return false;
}

// --- Packets (the port's game/graphics_char.cpp) ---

struct Corner {
  struct Pull {
    i32 bone = 0;
    float share = 0.0f;
    Vec3 at;  // in the bone's own space
  };
  std::array<Pull, 3> pulls;
  i32 normalBone = 0;
  Vec3 normal;
  Vec2 uv;
};
struct Mesh {
  std::vector<Corner> corners;
  std::vector<u32> indices;
};

// Reads the data in order; past its end it gives zeros and says so.
class Reader {
public:
  Reader(std::span<const u8> data, size_t at) : d_(data), at_(at) {}
  u8 Byte() { return Next(1) ? d_.U8(at_ - 1) : u8{0}; }
  u16 Half() { return Next(2) ? d_.U16(at_ - 2) : u16{0}; }
  i16 Short() { return static_cast<i16>(Half()); }
  u32 Word() { return Next(4) ? d_.U32(at_ - 4) : 0; }
  i32 Int() { return static_cast<i32>(Word()); }
  Vec3 Place() { return Next(12) ? d_.V3(at_ - 12) : Vec3{}; }
  void Skip(size_t bytes) { at_ += bytes; }
  void Align() { at_ = (at_ + 15) & ~size_t{15}; }
  bool Fail() { return failed_ = true, false; }
  bool Failed() const { return failed_; }
  // The next packet's DMA tag, without going past it: whether it is the one after the last batch.
  bool AtEnd() {
    constexpr u32 kLastPacket = 6;
    if (!d_.Has(at_, 4)) return !Fail();
    return (d_.U32(at_) >> 28 & 7) == kLastPacket;
  }

private:
  bool Next(size_t bytes) {
    if (!d_.Has(at_, bytes)) return Fail();
    at_ += bytes;
    return true;
  }
  Bytes d_;
  size_t at_;
  bool failed_ = false;
};

constexpr size_t kHeader = 48;  // before each array: a tag, codes for the unpacking and the like
constexpr int kMostInBatch = 1024;

// A bone's number from where its matrix was put for the program.
i32 BoneOf(u32 address) { return std::max((static_cast<i32>(address) - 14) / 4, 0); }

void AddStrip(Mesh& m, size_t first, int length) {
  for (int i = 2; i < length; ++i) {
    const u32 a = static_cast<u32>(first) + static_cast<u32>(i) - 2;  // every other triangle turned round
    m.indices.push_back(i & 1 ? a + 1 : a);
    m.indices.push_back(i & 1 ? a : a + 1);
    m.indices.push_back(a + 2);
  }
}

bool ReadRigid(Reader& r, Mesh& m) {
  while (!r.Failed() && !r.AtEnd()) {
    r.Skip(kHeader);
    const i32 strips = r.Int(), bone = BoneOf(r.Word());
    r.Skip(4);  // where its normals' matrix is
    const i32 count = r.Int();
    if (strips < 0 || strips > kMostInBatch || count < 0 || count > kMostInBatch || m.corners.size() > kMostVertices) return r.Fail();
    const size_t first = m.corners.size();
    int total = 0;
    for (int i = 0; i < strips; ++i) {
      const i32 length = r.Int();
      r.Skip(12);
      if (length < 0 || length > count - total) return r.Fail();
      AddStrip(m, first + static_cast<size_t>(total), length);
      total += length;
    }
    r.Skip(16);
    m.corners.resize(first + static_cast<size_t>(count));
    const std::span<Corner> v(m.corners.data() + first, static_cast<size_t>(count));
    r.Skip(kHeader);
    for (Corner& c : v) c.uv.x = static_cast<float>(r.Short()) / 4096.0f, c.uv.y = static_cast<float>(r.Short()) / 4096.0f;
    r.Align();
    r.Skip(kHeader);
    for (Corner& c : v) {
      c.normalBone = bone;
      c.normal.x = static_cast<float>(r.Short()) / 32768.0f, c.normal.y = static_cast<float>(r.Short()) / 32768.0f, c.normal.z = static_cast<float>(r.Short()) / 32768.0f;
    }
    r.Align();
    if (count > 0) {
      r.Skip(kHeader);
      for (Corner& c : v) c.pulls[0] = {bone, 1.0f, r.Place()};
      r.Align();
    }
    r.Skip(16);
  }
  return !r.Failed();
}

bool ReadBlended(Reader& r, Mesh& m) {
  struct Pooled {
    Vec3 v;
    i32 bone = 0;
  };
  // An array's header ends in its code, which has how many are in it.
  const auto countIn = [&r](size_t header) {
    r.Skip(header - 2);
    const int n = r.Byte();
    r.Skip(1);
    return n != 0 ? n : 256;
  };
  std::vector<Pooled> pool;
  std::vector<std::array<Corner::Pull, 3>> points;
  std::vector<i16> lengths;
  while (!r.Failed() && !r.AtEnd()) {
    r.Skip(kHeader);
    const i32 bones = r.Int(), strips = r.Int();
    r.Skip(8);  // how many corners and normals
    if (bones < 0 || bones > 64 || strips < 0 || strips > kMostInBatch || m.corners.size() > kMostVertices) return r.Fail();
    pool.clear();
    for (int b = 0; b < bones; ++b) {
      const i32 bone = BoneOf(r.Word()), positions = r.Int(), normals = r.Int();
      r.Skip(4);
      if (positions < 0 || positions > 256 || normals < 0 || normals > 256) return r.Fail();
      pool.resize(pool.size() + static_cast<size_t>(positions + normals), {{}, bone});
    }
    const size_t inPool = static_cast<size_t>(countIn(kHeader));
    if (inPool < pool.size()) return r.Fail();
    pool.resize(inPool);
    for (Pooled& p : pool) p.v = r.Place();
    r.Align();

    countIn(kHeader);
    std::array<u16, 3> shared;  // the points of three, two and one
    for (u16& n : shared) n = r.Half();
    points.clear();
    for (size_t kind = 0; kind < shared.size(); ++kind) {
      const size_t of = 3 - kind;
      for (int i = 0; i < shared[kind] && !r.Failed(); ++i) {
        std::array<u16, 3> from;
        std::array<float, 3> weight{1.0f, 0.0f, 0.0f};
        for (u16& f : from) f = r.Half();
        if (of > 1) {
          for (float& w : weight) w = static_cast<float>(r.Half()) / 32768.0f;
        }
        std::array<Corner::Pull, 3>& p = points.emplace_back();
        for (size_t k = 0; k < of; ++k) {
          if (from[k] >= pool.size()) return r.Fail();
          p[k] = {pool[from[k]].bone, std::min(weight[k], 1.0f), pool[from[k]].v};
        }
      }
    }
    r.Align();

    lengths.resize(static_cast<size_t>(countIn(16)));
    for (i16& n : lengths) n = r.Short();
    r.Align();
    if (static_cast<size_t>(strips) > lengths.size()) return r.Fail();

    const int corners = countIn(kHeader) / 2;
    const size_t first = m.corners.size();
    for (int i = 0; i < corners && !r.Failed(); ++i) {
      const u16 point = r.Half(), normal = r.Half();
      Corner c;
      c.uv.x = static_cast<float>(r.Short()) / 4096.0f, c.uv.y = static_cast<float>(r.Short()) / 4096.0f;
      if (point >= points.size() || normal >= pool.size()) return r.Fail();
      c.pulls = points[point];
      c.normal = pool[normal].v, c.normalBone = pool[normal].bone;
      m.corners.push_back(c);
    }
    int at = 0;
    for (int i = 0; i < strips; ++i) {
      const int length = lengths[static_cast<size_t>(i)];
      if (length < 0 || length > corners - at) return r.Fail();
      AddStrip(m, first + static_cast<size_t>(at), length);
      at += length;
    }
    r.Align();
    r.Skip(16);
  }
  return !r.Failed();
}

// --- How they stand ---

Placement Inverse(const Placement& p) {
  Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

bool Finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

// The turn that takes `from` to `to`, both around the origin, as nearly as there is one (Horn's way, with quaternions). False
// if more than one would do, as for places in one line.
bool TurnOf(std::span<const std::pair<Vec3, Vec3>> pairs, Placement& out) {
  std::array<std::array<double, 3>, 3> s{};
  double size = 0.0;
  for (const auto& [from, to] : pairs) {
    const std::array<double, 3> f{from.x, from.y, from.z}, t{to.x, to.y, to.z};
    for (size_t i = 0; i < 3; ++i) {
      size += f[i] * f[i];
      for (size_t j = 0; j < 3; ++j) s[i][j] += f[i] * t[j];
    }
  }
  double n[4][4] = {{s[0][0] + s[1][1] + s[2][2], s[1][2] - s[2][1], s[2][0] - s[0][2], s[0][1] - s[1][0]},
                    {s[1][2] - s[2][1], s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[2][0] + s[0][2]},
                    {s[2][0] - s[0][2], s[0][1] + s[1][0], -s[0][0] + s[1][1] - s[2][2], s[1][2] + s[2][1]},
                    {s[0][1] - s[1][0], s[2][0] + s[0][2], s[1][2] + s[2][1], -s[0][0] - s[1][1] + s[2][2]}};
  double v[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
  for (int sweep = 0; sweep < 24; ++sweep) {  // Jacobi's
    for (int p = 0; p < 4; ++p) {
      for (int q = p + 1; q < 4; ++q) {
        if (std::abs(n[p][q]) < 1e-14 * (size + 1e-30)) continue;
        const double theta = (n[q][q] - n[p][p]) / (2.0 * n[p][q]), t = (theta < 0 ? -1.0 : 1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1.0)), c = 1.0 / std::sqrt(t * t + 1.0), d = t * c;
        for (int k = 0; k < 4; ++k) {
          const double a = n[k][p], b = n[k][q];
          n[k][p] = c * a - d * b, n[k][q] = d * a + c * b;
        }
        for (int k = 0; k < 4; ++k) {
          const double a = n[p][k], b = n[q][k];
          n[p][k] = c * a - d * b, n[q][k] = d * a + c * b;
        }
        for (int k = 0; k < 4; ++k) {
          const double a = v[k][p], b = v[k][q];
          v[k][p] = c * a - d * b, v[k][q] = d * a + c * b;
        }
      }
    }
  }
  int best = 0;
  for (int i = 1; i < 4; ++i) best = n[i][i] > n[best][best] ? i : best;
  double next = -1e300;
  for (int i = 0; i < 4; ++i) next = i != best ? std::max(next, n[i][i]) : next;
  if (!(n[best][best] - next > 1e-4 * size) || !(size > 1e-12)) return false;
  const double w = v[0][best], x = v[1][best], y = v[2][best], z = v[3][best];
  const auto f = [](double a) { return static_cast<float>(a); };
  out.x = {f(1 - 2 * (y * y + z * z)), f(2 * (x * y + w * z)), f(2 * (x * z - w * y))};
  out.y = {f(2 * (x * y - w * z)), f(1 - 2 * (x * x + z * z)), f(2 * (y * z + w * x))};
  out.z = {f(2 * (x * z + w * y)), f(2 * (y * z - w * x)), f(1 - 2 * (x * x + y * y))};
  return Finite(out.x) && Finite(out.y) && Finite(out.z);
}

// The bones of a body, by the game's names for them.
constexpr std::pair<std::string_view, BodyPart> kBodyParts[] = {
    {"hips", BodyPart::Hips},           {"lower_back", BodyPart::LowerBack}, {"upper_back", BodyPart::Chest},     {"neck", BodyPart::Neck},
    {"head", BodyPart::Head},           {"l_clav", BodyPart::LeftCollar},    {"l_bicep", BodyPart::LeftUpperArm}, {"l_forearm", BodyPart::LeftForearm},
    {"l_hand", BodyPart::LeftHand},     {"r_clav", BodyPart::RightCollar},   {"r_bicep", BodyPart::RightUpperArm}, {"r_forearm", BodyPart::RightForearm},
    {"r_hand", BodyPart::RightHand},    {"l_thigh", BodyPart::LeftThigh},    {"l_calf", BodyPart::LeftCalf},      {"l_foot", BodyPart::LeftFoot},
    {"r_thigh", BodyPart::RightThigh},  {"r_calf", BodyPart::RightCalf},     {"r_foot", BodyPart::RightFoot},     {"board", BodyPart::Board}};

}  // namespace

// Its rows are what the bone's own axes are there.
Placement BonePlace(Vec3 at, Vec3 angles) {
  const float sx = ssx::same::Sin(angles.x), cx = ssx::same::Cos(angles.x), sy = ssx::same::Sin(angles.y), cy = ssx::same::Cos(angles.y), sz = ssx::same::Sin(angles.z), cz = ssx::same::Cos(angles.z);
  return {{cy * cz, -cy * sz, sy}, {sx * sy * cz + cx * sz, cx * cz - sx * sy * sz, -sx * cy}, {sx * sz - cx * sy * cz, cx * sz * sy + sx * cz, cx * cy}, at * kMetres};
}

bool BuildRider(std::span<const PartModels> models, std::span<const games::common::ShapeImage> textures, online::Character& out, RiderParts& parts, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  constexpr size_t kLevels = std::tuple_size_v<decltype(PartModels::names)>;
  struct Level {
    std::vector<std::pair<Model, std::vector<i32>>> models;  // with the figure's bone for each number in the packets
  };
  std::array<Level, kLevels> levels;
  out.figure = {}, out.simpler.clear(), out.anatomy.bones.clear();

  // The bones: those of the parts seen from near, in the game's order.
  std::map<u8, size_t> partOf;  // by the parts' numbers
  std::vector<Model> near;
  for (const PartModels& m : models) {
    if (m.names[0].empty()) continue;
    Model model;
    if (!ReadModel(m.files[0], m.names[0], model)) return fail("the model " + m.names[0] + " can't be read");
    const Bytes d(model.data);
    RiderParts::Part& part = parts.parts.emplace_back(RiderParts::Part{.id = model.id, .firstBone = out.anatomy.bones.size(), .placed = m.placed});
    if (!partOf.try_emplace(model.id, parts.parts.size() - 1).second) return fail("a part is there twice");
    for (size_t s = 0; s < model.spotCount; ++s) {
      const RiderParts::Spot spot{d.V3(model.spots + s * kSpot), d.I32(model.spots + s * kSpot + 12)};
      if (spot.bone < 0 || static_cast<size_t>(spot.bone) >= model.boneCount) return fail("a place on a part belongs to nothing");
      part.spots.push_back(spot);
    }
    for (size_t b = 0; b < model.boneCount; ++b) {
      const size_t at = model.bones + b * kBone;
      const i32 on = d.I16(at + 0x10), parent = d.I16(at + 0x12);
      online::Anatomy::Bone bone;
      if (model.id == kPartBody || model.id == kPartBoard) {
        const std::string name = Name(d, at);
        const auto known = std::find_if(std::begin(kBodyParts), std::end(kBodyParts), [&](const auto& k) { return k.first == name; });
        if (known != std::end(kBodyParts)) bone.part = known->second;
      }
      if (parent >= 0) {
        const auto of = partOf.find(static_cast<u8>(on));
        if (on < 0 || of == partOf.end()) return fail("a bone hangs from nothing");
        const size_t from = parts.parts[of->second].firstBone + static_cast<size_t>(parent);
        if (from >= out.anatomy.bones.size()) return fail("a bone hangs from a later one");
        bone.parent = static_cast<i32>(from);
      }
      const Vec3 place = d.V3(at + 0x14);
      if (!Finite(place) || online::Length(place) > 1000.0f) return fail("a bone is nowhere");
      if (bone.part == BodyPart::Head) parts.head = out.anatomy.bones.size();
      if (bone.part == BodyPart::Board) parts.board = out.anatomy.bones.size();
      part.at.push_back(place), part.parents.push_back(bone.parent);
      out.anatomy.bones.push_back(bone);
    }
    near.push_back(std::move(model));
  }
  const size_t bones = out.anatomy.bones.size();
  if (bones == 0 || bones > 255) return fail("no bones, or too many");
  parts.bones = bones;

  // Every level's models, and which bone their packets mean by a number: that of a matrix, in the order of the parts, where
  // each has room for its bones and for those it borrows. Whoever borrows has its own list of them (drawBlendedModel).
  for (size_t level = 0; level < kLevels; ++level) {
    std::vector<i32> matrices;
    for (size_t i = 0; i < models.size(); ++i) {
      if (models[i].names[level].empty()) continue;
      Model model;
      if (!ReadModel(models[i].files[level], models[i].names[level], model)) {
        log::Warn("SSX (2000): a rider's model {} can't be read", models[i].names[level]);
        continue;
      }
      const auto part = partOf.find(model.id);
      std::vector<i32> own;
      for (size_t b = 0; b < model.boneCount; ++b) {
        const bool known = part != partOf.end() && b < parts.parts[part->second].at.size();
        own.push_back(known ? static_cast<i32>(parts.parts[part->second].firstBone + b) : 0);
      }
      matrices.insert(matrices.end(), own.begin(), own.end());
      matrices.resize(matrices.size() + model.borrowed.size());
      if (!model.borrowed.empty()) {
        for (const i32 b : model.borrowed) own.push_back(b >= 0 && static_cast<size_t>(b) < matrices.size() ? matrices[static_cast<size_t>(b)] : 0);
      } else {
        own.clear();
      }
      levels[level].models.emplace_back(std::move(model), std::move(own));
    }
    for (auto& [model, numbers] : levels[level].models) {
      if (model.borrowed.empty()) numbers = matrices;
    }
  }

  // Their meshes, still in the spaces of their bones.
  struct Drawn {
    u8 id = 0;
    std::string texture;
    Mesh mesh;
  };
  std::array<std::vector<Drawn>, kLevels> drawn;
  for (size_t level = 0; level < kLevels; ++level) {
    for (const auto& [model, numbers] : levels[level].models) {
      const Bytes d(model.data);
      for (size_t i = 0; i < model.materialCount; ++i) {
        const size_t at = model.materials + i * kMaterial;
        const u32 flags = d.U32(at), texture = d.U32(at + 4);
        // Only the first four letters count (findTextureId): what follows them isn't always a name's end.
        Drawn part{.id = model.id, .texture = texture < model.nameCount ? Name(d, texture * kName).substr(0, 4) : std::string(), .mesh = {}};
        Reader rigid(model.data, d.U32(at + 0x0C)), blended(model.data, d.U32(at + 0x14));
        if (((flags & kRigid) != 0 && !ReadRigid(rigid, part.mesh)) || ((flags & kSkinned) != 0 && !ReadBlended(blended, part.mesh))) return fail("a rider's packets are damaged");
        for (Corner& c : part.mesh.corners) {
          const auto bone = [&](i32& b) { b = static_cast<size_t>(b) < numbers.size() ? numbers[static_cast<size_t>(b)] : 0; };
          bone(c.normalBone);
          for (Corner::Pull& p : c.pulls) {
            if (p.share > 0.0f) bone(p.bone);
            if (!Finite(p.at)) return fail("a rider has a place that isn't one");
          }
        }
        if (!part.mesh.indices.empty()) drawn[level].push_back(std::move(part));
      }
    }
  }

  // The files don't say how the bones are turned while somebody just stands there: the game always has an animation. But a
  // place that several bones pull is given in the space of each, and it is the same place. So each bone is turned as it has to
  // be for that, from the hips on, which stand upright here and face along -y with their left at +x.
  struct Shared {
    size_t other;
    Vec3 own, theirs;
  };
  std::vector<std::vector<Shared>> shared(bones);
  for (const std::vector<Drawn>& level : drawn) {
    for (const Drawn& part : level) {
      for (const Corner& c : part.mesh.corners) {
        for (const Corner::Pull& a : c.pulls) {
          for (const Corner::Pull& b : c.pulls) {
            if (a.share > 0.0f && b.share > 0.0f && a.bone > b.bone) shared[static_cast<size_t>(a.bone)].push_back({static_cast<size_t>(b.bone), a.at * kMetres, b.at * kMetres});
          }
        }
      }
    }
  }
  constexpr Placement kUpright{{1, 0, 0}, {0, 0, 1}, {0, -1, 0}, {}};
  std::vector<Placement> rests(bones);
  for (const RiderParts::Part& part : parts.parts) {
    for (size_t b = 0; b < part.at.size(); ++b) {
      const size_t bone = part.firstBone + b;
      const i32 parent = part.parents[b];
      Placement& rest = rests[bone];
      rest = parent >= 0 ? rests[static_cast<size_t>(parent)] : kUpright;
      rest.offset = parent >= 0 ? rests[static_cast<size_t>(parent)].Point(part.at[b] * kMetres) : Vec3{};
      std::vector<std::pair<Vec3, Vec3>> pairs;
      for (const Shared& s : shared[bone]) pairs.emplace_back(s.own, rests[s.other].Point(s.theirs) - rest.offset);
      if (parent < 0 || !TurnOf(pairs, rest)) continue;
      float off = 0.0f;
      for (const auto& [from, to] : pairs) off = std::max(off, online::Length(rest.Direction(from) - to));
      log::Detail("SSX (2000): a rider's bone {} is found from {} places, {:.2f} mm off at most", bone, pairs.size(), off * 1000.0f);
    }
  }

  // On the ground.
  const auto place = [&](const Corner& c) {
    Vec3 at;
    float sum = 0.0f;
    for (const Corner::Pull& p : c.pulls) at = at + rests[static_cast<size_t>(p.bone)].Point(p.at * kMetres) * p.share, sum += p.share;
    return sum > 0.0f ? at * (1.0f / sum) : at;
  };
  float sole = 0.0f;
  for (const Drawn& part : drawn[0]) {
    for (const Corner& c : part.mesh.corners) {
      const BodyPart on = out.anatomy.bones[static_cast<size_t>(c.pulls[0].bone)].part;
      if (on == BodyPart::LeftFoot || on == BodyPart::RightFoot) sole = std::min(sole, place(c).z);
    }
  }
  for (size_t b = 0; b < bones; ++b) {
    if (out.anatomy.bones[b].part != BodyPart::Board) rests[b].offset.z -= sole;
    out.figure.intoBones.push_back(Inverse(rests[b]));
  }

  const auto skin = [&](const std::vector<Drawn>& from, online::Figure& figure) {
    std::map<std::string, i32> used;
    for (const Drawn& part : from) {
      const auto [texture, added] = used.try_emplace(part.texture, -1);
      if (added) {
        const auto found = std::find_if(textures.begin(), textures.end(), [&](const games::common::ShapeImage& s) { return s.shortName.substr(0, 4) == part.texture; });
        if (found != textures.end() && !found->image.Empty()) {
          texture->second = static_cast<i32>(figure.textures.size());
          Image& image = figure.textures.emplace_back(found->image);
          if (found->storedAlpha) online::WidenAlpha(image);
        }
      }
      const u32 first = static_cast<u32>(figure.vertices.size());
      online::FigurePart to{.texture = texture->second, .underfoot = part.id == kPartBoard, .firstIndex = static_cast<u32>(figure.indices.size()), .indexCount = static_cast<u32>(part.mesh.indices.size())};
      for (const Corner& c : part.mesh.corners) {
        online::FigureVertex v{.position = place(c), .normal = rests[static_cast<size_t>(c.normalBone)].Direction(c.normal), .uv = c.uv, .shares = {}};
        float sum = 0.0f;
        for (const Corner::Pull& p : c.pulls) sum += p.share;
        for (size_t i = 0; i < c.pulls.size(); ++i) v.bones[i] = static_cast<u8>(c.pulls[i].bone), v.shares[i] = sum > 0.0f ? c.pulls[i].share / sum : i == 0 ? 1.0f : 0.0f;
        figure.vertices.push_back(v);
      }
      for (const u32 i : part.mesh.indices) figure.indices.push_back(first + i);
      figure.parts.push_back(to);
    }
  };
  skin(drawn[0], out.figure);
  for (size_t level = 1; level < kLevels; ++level) {
    online::Figure figure{.intoBones = out.figure.intoBones};
    skin(drawn[level], figure);
    if (figure.vertices.empty()) break;
    out.simpler.push_back(std::move(figure));
  }
  log::Detail("SSX (2000): a rider of {} parts, {} bones and {} vertices, {} and {} farther away", out.figure.parts.size(), bones, out.figure.vertices.size(), !out.simpler.empty() ? out.simpler[0].vertices.size() : 0,
             out.simpler.size() > 1 ? out.simpler[1].vertices.size() : 0);
  if (!online::ValidFigure(out.figure, error) || !std::all_of(out.simpler.begin(), out.simpler.end(), [&](const online::Figure& f) { return online::ValidFigure(f, error); })) return false;
  return online::ValidAnatomy(out.anatomy, out.figure, error);
}

}  // namespace ssx::online::ssx1
