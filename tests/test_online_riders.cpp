// Characters of one game in another's race: the packets their models are in, what their bones are called, and SSX 3's bones
// put into a body that isn't one of its own. Everything here is made up.
#include "guests.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/online/figure.h"
#include "test_framework.h"

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

using namespace ssx;
using namespace ssx::online;

namespace {

struct Packets {
  std::vector<u8> bytes;
  template <class T>
  void Put(T v) {
    const size_t at = bytes.size();
    bytes.resize(at + sizeof(T));
    std::memcpy(bytes.data() + at, &v, sizeof(T));
  }
  void Code(u32 command, u32 count, u32 address) { Put(command << 24 | count << 16 | address); }
};

// One batch of a strip of three vertices, on the second of its matrices.
std::vector<u8> OneTriangle(u32 firstMatrix) {
  Packets p;
  for (int i = 0; i < 4; ++i) p.Put(u32{0});  // the tag, filled in below
  p.Code(0x6C, 3, 0);                         // the header: 3 of 4 floats' size
  for (const u32 v : {0u, 0u, 0u, 0u, 1u, 0u, 0u, 3u, 3u, 0u, 0u, 0u}) p.Put(v);
  p.Code(0x6D, 3, 0x40);
  for (int i = 0; i < 3; ++i) p.Put(static_cast<i16>(2048 * i)), p.Put(i16{4096}), p.Put(static_cast<i16>(firstMatrix + 4)), p.Put(i16{0});
  p.Code(0x69, 3, 0x41);
  for (int i = 0; i < 3; ++i) p.Put(i16{0}), p.Put(i16{0}), p.Put(static_cast<i16>(-32768));
  while (p.bytes.size() % 4 != 0) p.Put(u8{0});
  p.Code(0x68, 3, 0x42);
  for (int i = 0; i < 3; ++i) p.Put(static_cast<float>(i)), p.Put(2.0f), p.Put(-1.0f);
  p.Code(0x14, 0, 0);
  while (p.bytes.size() % 16 != 0) p.Put(u8{0});
  const u32 tag = 7u << 28 | static_cast<u32>(p.bytes.size() / 16 - 1);
  std::memcpy(p.bytes.data(), &tag, 4);
  return p.bytes;
}

struct Known {
  BodyPart part;
  int parent;  // among these
  Vec3 at;     // m, as they are modelled
  const char* bone;
  const char* second = nullptr;  // SSX 3's other bone on the way to the next part
};
constexpr Known kBody[] = {
    {BodyPart::Hips, -1, {0, 0, 1.0f}, "hips"},
    {BodyPart::LowerBack, 0, {0, 0, 1.1f}, "lowerspine", "middlespine"},
    {BodyPart::Chest, 1, {0, 0, 1.3f}, "upperspine"},
    {BodyPart::Neck, 2, {0, 0, 1.5f}, "neck"},
    {BodyPart::Head, 3, {0, 0, 1.6f}, "head"},
    {BodyPart::LeftCollar, 2, {0.05f, 0, 1.45f}, "clavicleleft"},
    {BodyPart::LeftUpperArm, 5, {0.2f, 0, 1.45f}, "bicepleft", "biceptwistleft"},
    {BodyPart::LeftForearm, 6, {0.5f, 0, 1.45f}, "forearmleft"},
    {BodyPart::LeftHand, 7, {0.75f, 0, 1.45f}, "handleft"},
    {BodyPart::RightCollar, 2, {-0.05f, 0, 1.45f}, "clavicleright"},
    {BodyPart::RightUpperArm, 9, {-0.2f, 0, 1.45f}, "bicepright", "biceptwistright"},
    {BodyPart::RightForearm, 10, {-0.5f, 0, 1.45f}, "forearmright"},
    {BodyPart::RightHand, 11, {-0.75f, 0, 1.45f}, "handright"},
    {BodyPart::LeftThigh, 0, {0.1f, 0, 0.95f}, "thighleft"},
    {BodyPart::LeftCalf, 13, {0.15f, 0, 0.5f}, "shinleft"},
    {BodyPart::LeftFoot, 14, {0.2f, 0, 0.1f}, "footleft"},
    {BodyPart::RightThigh, 0, {-0.1f, 0, 0.95f}, "thighright"},
    {BodyPart::RightCalf, 16, {-0.15f, 0, 0.5f}, "shinright"},
    {BodyPart::RightFoot, 17, {-0.2f, 0, 0.1f}, "footright"},
    {BodyPart::Board, -1, {0, 0, 0}, "board_rootg", "board_childg"},
};

struct Bone {
  char name[16]{};
  i16 parentPart = -1, parent = -1;
  u16 channels = 3;
  i16 flip = 0;
  u8 flips[4]{}, pad[4]{};
  float offset[4]{}, turn[4]{0, 0, 0, 1}, flipScale[4]{};
};
static_assert(sizeof(Bone) == ssx3::SkeletonPart::kBoneBytes);

Bone BoneOf(const ssx3::SkeletonPart& part, size_t i) {
  Bone b;
  std::memcpy(&b, part.bones[i].data(), sizeof(b));
  return b;
}

// SSX 3's bones, on somebody of these measures.
ssx3::Skeleton Bones() {
  ssx3::Skeleton s;
  s.parts.resize(2);
  s.parts[0].id = 0, s.parts[1].id = 1;
  std::vector<std::pair<int, Vec3>> last;  // of each of kBody: its last bone and where that is
  for (const Known& k : kBody) {
    ssx3::SkeletonPart& to = s.parts[k.part == BodyPart::Board ? 1 : 0];
    int parent = k.parent >= 0 ? last[static_cast<size_t>(k.parent)].first : -1;
    Vec3 from = k.parent >= 0 ? last[static_cast<size_t>(k.parent)].second : Vec3{}, at = k.at;
    for (const char* name : {k.bone, k.second}) {
      if (!name) continue;
      Bone b;
      std::memcpy(b.name, name, std::strlen(name));
      if (parent >= 0) b.parentPart = to.id, b.parent = static_cast<i16>(parent);
      if (name == k.second && k.part != BodyPart::Board) {  // halfway to the next part, which comes after it here
        const Known& next = kBody[&k - kBody + 1];
        at = k.at + (next.at - k.at) * 0.5f;
      }
      const Vec3 way = (at - from) * 100.0f;
      b.offset[0] = way.x, b.offset[1] = way.y, b.offset[2] = way.z;
      parent = static_cast<int>(to.bones.size()), from = at;
      std::memcpy(to.bones.emplace_back().data(), &b, sizeof(b));
    }
    last.emplace_back(parent, from);
  }
  return s;
}

// Somebody of another game, `taller` than that, with a vertex at each of their bones.
Character Guest(float taller) {
  Character c;
  c.id = "other/rider/one";
  for (const Known& k : kBody) {
    const Vec3 at = k.at * taller;
    c.anatomy.bones.push_back({k.part, k.parent});
    c.figure.intoBones.push_back({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, at * -1.0f});
    FigureVertex v;
    v.position = at, v.normal = {0, 0, 1};
    v.bones = {static_cast<u8>(&k - kBody), 0, 0}, v.shares = {1, 0, 0};
    c.figure.vertices.push_back(v);
  }
  c.figure.indices = {0, 1, 2};
  FigurePart part;
  part.indexCount = 3;
  c.figure.parts.push_back(part);
  return c;
}

}  // namespace

SSX_TEST(SkinPacketsGiveTheirTriangles) {
  constexpr u32 kFirst = 0x11;
  const std::vector<u8> good = OneTriangle(kFirst);
  const auto batches = games::common::ReadSkinPackets(good, 0, kFirst);
  CHECK_EQ(batches.size(), size_t{1});
  if (batches.size() != 1 || batches[0].vertices.size() != 3) return;
  CHECK(batches[0].strips == std::vector<u32>{3});
  const auto& v = batches[0].vertices[2];
  CHECK_EQ(v.matrix, 1u);
  CHECK(v.uv[0] == 1.0f && v.uv[1] == 1.0f && v.normal[2] == -1.0f && v.position[0] == 2.0f && v.position[2] == -1.0f);
  // However it is cut short or damaged, it only gives less, or something wrong.
  for (size_t size = 0; size < good.size(); ++size) (void)games::common::ReadSkinPackets(std::span(good).first(size), 0, kFirst);
  for (size_t at = 0; at < good.size(); ++at) {
    std::vector<u8> bad = good;
    bad[at] ^= 0xFF;
    for (const auto& b : games::common::ReadSkinPackets(bad, 0, kFirst)) CHECK(b.vertices.size() <= 256);
  }
  CHECK(games::common::ReadSkinPackets(good, good.size() + 100, kFirst).empty());
}

SSX_TEST(BodiesHaveEveryPartOnce) {
  std::string error;
  Character c = Guest(1.0f);
  CHECK(ValidAnatomy(c.anatomy, c.figure, &error));
  Anatomy twice = c.anatomy;
  twice.bones[8].part = BodyPart::Head;  // and no left hand
  CHECK(!ValidAnatomy(twice, c.figure, &error));
  Anatomy round = c.anatomy;
  round.bones[3].parent = 4;
  CHECK(!ValidAnatomy(round, c.figure, &error));
  Anatomy few = c.anatomy;
  few.bones.pop_back();
  CHECK(!ValidAnatomy(few, c.figure, &error));
  Anatomy none = c.anatomy;
  none.size = std::nanf("");
  CHECK(!ValidAnatomy(none, c.figure, &error));
}

SSX_TEST(GuestsKeepTheirMeasuresOnSsx3Bones) {
  constexpr float kTaller = 1.25f;
  std::string error;
  ssx3::Skeleton s = Bones();
  Character c = Guest(kTaller);
  c.simpler.push_back(c.figure);
  CHECK(ssx3::PutOnBones(s, c, &error));
  CHECK_EQ(c.figure.intoBones.size(), s.parts[0].bones.size() + s.parts[1].bones.size());
  CHECK_EQ(c.simpler[0].intoBones.size(), c.figure.intoBones.size());
  // Where each bone is now: their own places, not those of SSX 3's rider. The first is wherever an animation puts it.
  std::vector<Vec3> at;
  for (const ssx3::SkeletonPart& part : s.parts) {
    const size_t first = at.size();
    for (size_t i = 0; i < part.bones.size(); ++i) {
      const Bone b = BoneOf(part, i);
      Vec3 p = Vec3{b.offset[0], b.offset[1], b.offset[2]} * 0.01f;
      if (b.parent >= 0) p = p + at[first + static_cast<size_t>(b.parent)];
      else if (first == 0) p = kBody[0].at * kTaller;
      at.push_back(p);
      for (const Known& k : kBody) {
        if (k.part != BodyPart::Board && std::strcmp(k.bone, b.name) == 0) CHECK(Length(p - k.at * kTaller) < 0.001f);
      }
    }
  }
  // Standing as they are modelled, their skin is where it was.
  std::vector<Placement> stands;
  for (const Vec3 p : at) stands.push_back({{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, p});
  for (size_t i = 0; i + 1 < c.figure.vertices.size(); ++i) {
    const FigureVertex& v = c.figure.vertices[i];
    Vec3 to;
    for (size_t k = 0; k < v.bones.size(); ++k) to = to + stands[v.bones[k]].Point(c.figure.intoBones[v.bones[k]].Point(v.position)) * v.shares[k];
    CHECK(Length(to - v.position) < 0.001f);
  }
  // One whose game doesn't say what their bones are can't be moved.
  Character unknown = Guest(1.0f);
  unknown.anatomy.bones.clear();
  ssx3::Skeleton again = Bones();
  CHECK(!ssx3::PutOnBones(again, unknown, &error) && !error.empty());
  // Nor can anybody by a skeleton without legs.
  Character other = Guest(1.0f);
  again.parts[0].bones.resize(12);
  CHECK(!ssx3::PutOnBones(again, other, &error));
}

SSX_TEST(Ssx3SaysWhatItsRidersBonesAre) {
  ssx3::Build build;
  build.size = 0.85f, build.goofy = true;
  const Anatomy a = ssx3::AnatomyOf(Bones(), build);
  Figure figure;
  figure.intoBones.resize(a.bones.size());
  std::string error;
  CHECK(ValidAnatomy(a, figure, &error));
  CHECK(a.size == 0.85f && a.goofy);
  // The second of two on the way goes along with the first.
  CHECK(a.bones[1].part == BodyPart::LowerBack && a.bones[2].part == BodyPart::Other && a.bones[2].parent == 1);
  // Without bones it is nobody other games can take in.
  ssx3::Skeleton few = Bones();
  few.parts[0].bones.resize(12);
  const Anatomy less = ssx3::AnatomyOf(few, build);
  figure.intoBones.resize(less.bones.size());
  CHECK(!ValidAnatomy(less, figure, &error));
}
