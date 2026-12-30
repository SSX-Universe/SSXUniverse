#include "guests.h"

#include "effect_textures.h"
#include "pose.h"
#include "riders.h"
#include "show.h"
#include "ssx/core/log.h"
#include "ssx/games/ssx3/events.h"
#include "animation/animmodel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::ssx3 {
namespace {

using online::BodyPart;
using online::Vec3;

constexpr float kMetres = 0.01f;

// This game's bones and what they are on anybody. It has more than one for the small of the back and the upper arm, one
// after another towards the next part.
struct KnownBone {
  std::string_view name;
  BodyPart part;
  BodyPart towards = BodyPart::Other;  // on the way there
  bool asTheyStand = false;            // turned as here where they stand upright; otherwise as the bone itself lies
};
constexpr KnownBone kKnown[] = {
    {"hips", BodyPart::Hips, {}, true},
    {"lowerspine", BodyPart::LowerBack, {}, true},
    {"middlespine", BodyPart::LowerBack, BodyPart::Chest, true},
    {"upperspine", BodyPart::Chest, {}, true},
    {"neck", BodyPart::Neck, {}, true},
    {"head", BodyPart::Head, {}, true},
    {"clavicleleft", BodyPart::LeftCollar},
    {"bicepleft", BodyPart::LeftUpperArm},
    {"biceptwistleft", BodyPart::LeftUpperArm, BodyPart::LeftForearm},
    {"forearmleft", BodyPart::LeftForearm},
    {"handleft", BodyPart::LeftHand},
    {"clavicleright", BodyPart::RightCollar},
    {"bicepright", BodyPart::RightUpperArm},
    {"biceptwistright", BodyPart::RightUpperArm, BodyPart::RightForearm},
    {"forearmright", BodyPart::RightForearm},
    {"handright", BodyPart::RightHand},
    {"thighleft", BodyPart::LeftThigh},
    {"shinleft", BodyPart::LeftCalf},
    {"footleft", BodyPart::LeftFoot, {}, true},
    {"thighright", BodyPart::RightThigh},
    {"shinright", BodyPart::RightCalf},
    {"footright", BodyPart::RightFoot, {}, true},
    {"board_rootg", BodyPart::Board, {}, true},
    {"board_childg", BodyPart::Board, {}, true},
};

// The turn by quarters that brings a bone's own axes closest to how this game has them along the same bone: both have
// bones along their first axis, but knees and elbows bend about another one.
Quat SquareTo(const Quat& theirs, const Quat& ours) {
  constexpr float kQuarter = 1.57079633f;
  Quat best;
  float most = -1.0f;
  for (int tip = 0; tip < 6; ++tip) {
    const Quat first = tip < 4 ? Quat::About({0, 1, 0}, kQuarter * static_cast<float>(tip)) : Quat::About({0, 0, 1}, tip == 4 ? kQuarter : -kQuarter);
    for (int roll = 0; roll < 4; ++roll) {
      const Quat turn = first * Quat::About({1, 0, 0}, kQuarter * static_cast<float>(roll)), q = theirs * turn;
      const float same = std::abs(q.x * ours.x + q.y * ours.y + q.z * ours.z + q.w * ours.w);
      if (same > most) most = same, best = turn;
    }
  }
  return best;
}

}  // namespace

void AdaptGuestCourse(const std::string& filesDir, online::Course& course) {
  EffectTextures effects(filesDir);
  // Tracks in the snow, riders' shadows and falling snow belong to how the game rides, not to the course: those of a course
  // that has its own are left out for this game's.
  SetLook(effects, course);
  if (course.flake < 0) course.flake = effects.Find("sfal", course);
  if (course.glint < 0) course.glint = effects.Find("gltr", course);
  // A course that doesn't say how riders are lit has the engine's plain light.
  if (course.riderLight.values.empty()) course.riderLight.values.emplace_back();
}

online::Anatomy AnatomyOf(const Skeleton& skeleton, const Build& build) {
  online::Anatomy out{.size = build.size, .goofy = build.goofy};
  std::array<bool, static_cast<size_t>(BodyPart::Count)> had{};
  for (const SkeletonPart& part : skeleton.parts) {
    const size_t start = out.bones.size();
    for (const auto& bytes : part.bones) {
      game::tMdfBone bone;
      std::memcpy(&bone, bytes.data(), sizeof(bone));
      online::Anatomy::Bone to;
      if (bone.mParentId >= 0) {
        size_t of = 0;
        for (const SkeletonPart& q : skeleton.parts) {
          if (q.id == bone.mParentPartId) break;
          of += q.bones.size();
        }
        to.parent = static_cast<i32>(of) + bone.mParentId;
        if (to.parent >= static_cast<i32>(out.bones.size())) to.parent = out.bones.size() > start ? static_cast<i32>(start) : -1;
      }
      const auto known = std::find_if(std::begin(kKnown), std::end(kKnown), [&](const KnownBone& k) { return std::strncmp(k.name.data(), bone.mName, sizeof(bone.mName)) == 0; });
      // The first of two is the part, and the other goes along with it.
      if (known != std::end(kKnown) && !std::exchange(had[static_cast<size_t>(known->part)], true)) to.part = known->part;
      out.bones.push_back(to);
    }
  }
  return out;
}

bool PutOnBones(Skeleton& skeleton, online::Character& character, std::string* error) {
  if (character.anatomy.bones.empty()) {
    if (error) *error = "their game doesn't say what their bones are";
    return false;
  }
  if (!online::ValidAnatomy(character.anatomy, character.figure, error)) return false;
  struct Bone {
    game::tMdfBone* bone;
    i32 parent;
    const KnownBone* known = nullptr;
    Pose rest;    // of this game's, in metres
    Pose theirs;  // the same bone on them, as they are modelled
  };
  std::vector<Bone> bones;
  std::array<i32, static_cast<size_t>(BodyPart::Count)> first;
  first.fill(-1);
  for (SkeletonPart& part : skeleton.parts) {
    const size_t start = bones.size();
    for (auto& bytes : part.bones) {
      Bone b{.bone = reinterpret_cast<game::tMdfBone*>(bytes.data()), .parent = -1};
      if (b.bone->mParentId >= 0) {
        size_t of = 0;
        for (const SkeletonPart& q : skeleton.parts) {
          if (q.id == b.bone->mParentPartId) break;
          of += q.bones.size();
        }
        b.parent = static_cast<i32>(of) + b.bone->mParentId;
        if (b.parent >= static_cast<i32>(bones.size())) b.parent = static_cast<i32>(start) < static_cast<i32>(bones.size()) ? static_cast<i32>(start) : -1;
      }
      const float* o = b.bone->mOffset;
      const float* q = b.bone->mQuaternion;
      const Pose local{Quat{q[0], q[1], q[2], q[3]}.Unit(), Vec3{o[0], o[1], o[2]} * kMetres};
      b.rest = b.parent >= 0 ? bones[static_cast<size_t>(b.parent)].rest * local : local;
      const auto known = std::find_if(std::begin(kKnown), std::end(kKnown), [&](const KnownBone& k) { return std::strncmp(k.name.data(), b.bone->mName, sizeof(b.bone->mName)) == 0; });
      if (known != std::end(kKnown)) {
        b.known = known;
        i32& slot = first[static_cast<size_t>(known->part)];
        // The last of those in one place, which moves with all before it: a board turns about its second one.
        if (slot < 0 || known->part == BodyPart::Board) slot = static_cast<i32>(bones.size());
      }
      bones.push_back(b);
    }
  }
  if (!std::all_of(first.begin() + 1, first.end(), [](i32 b) { return b >= 0; }) || bones.size() > 255) {
    if (error) *error = "this game's rider lacks a bone";
    return false;
  }

  // Where theirs are as they are modelled.
  const std::vector<online::Anatomy::Bone>& anatomy = character.anatomy.bones;
  std::array<Pose, static_cast<size_t>(BodyPart::Count)> guest;
  for (size_t i = 0; i < anatomy.size(); ++i) guest[static_cast<size_t>(anatomy[i].part)] = ToPose(character.figure.intoBones[i]).Inverse();
  const auto of = [&](BodyPart part) -> const Pose& { return guest[static_cast<size_t>(part)]; };
  // One who was made on the body of a rider of this game rides just as that one: the bones stay as they are, to the last bit.
  bool own = online::ContentGame(character.as) == "ssx3";
  for (size_t p = 1; p < first.size(); ++p) own = own && online::Length(bones[static_cast<size_t>(first[p])].rest.place - guest[p].place) < 1e-3f;
  std::vector<float> along(bones.size(), 0.0f);  // how far on the way to the next part a bone is
  for (size_t i = 0; i < bones.size(); ++i) {
    Bone& b = bones[i];
    if (!b.known) {  // as it hangs there
      const Pose& p = b.parent >= 0 ? bones[static_cast<size_t>(b.parent)].rest : Pose{};
      b.theirs = (b.parent >= 0 ? bones[static_cast<size_t>(b.parent)].theirs : Pose{}) * (p.Inverse() * b.rest);
      continue;
    }
    const Pose& g = of(b.known->part);
    b.theirs = {b.known->asTheyStand ? b.rest.turn : (g.turn * SquareTo(g.turn, b.rest.turn)).Unit(), g.place};
    if (b.known->towards != BodyPart::Other) {
      const Vec3 from = bones[static_cast<size_t>(first[static_cast<size_t>(b.known->part)])].rest.place, to = bones[static_cast<size_t>(first[static_cast<size_t>(b.known->towards)])].rest.place;
      const float whole = online::Length(to - from);
      along[i] = whole > 0.001f ? std::clamp(online::Length(b.rest.place - from) / whole, 0.0f, 1.0f) : 0.0f;
      b.theirs.place = g.place + (of(b.known->towards).place - g.place) * along[i];
    }
  }
  // One who was made on the body of a rider of this game rides just as that one: what comes out the same but for rounding stays as
  // it is, as the last bit already makes another ride of it.
  const float same = online::ContentGame(character.as) == "ssx3" ? 0.01f : -1.0f;  // cm
  std::vector<online::Placement> into;
  for (Bone& b : bones) {
    if (own) b.theirs = b.rest;
    into.push_back(ToPlacement(b.theirs.Inverse()));
    if (own || b.parent < 0) continue;
    const Vec3 offset = bones[static_cast<size_t>(b.parent)].theirs.Inverse().Point(b.theirs.place) * (1.0f / kMetres);
    if (online::Length(offset - Vec3{b.bone->mOffset[0], b.bone->mOffset[1], b.bone->mOffset[2]}) <= same) continue;
    b.bone->mOffset[0] = offset.x, b.bone->mOffset[1] = offset.y, b.bone->mOffset[2] = offset.z;
  }

  // Their skin goes from their bones to these: where there are two for one of theirs, over from the first to the second.
  std::vector<BodyPart> partOf(anatomy.size());
  for (size_t i = 0; i < anatomy.size(); ++i) {
    size_t at = i;
    while (anatomy[at].part == BodyPart::Other && anatomy[at].parent >= 0) at = static_cast<size_t>(anatomy[at].parent);
    partOf[i] = anatomy[at].part == BodyPart::Other ? BodyPart::Hips : anatomy[at].part;
  }
  std::array<i32, static_cast<size_t>(BodyPart::Count)> second;
  second.fill(-1);
  for (size_t i = 0; i < bones.size(); ++i) {
    if (bones[i].known && bones[i].known->towards != BodyPart::Other) second[static_cast<size_t>(bones[i].known->part)] = static_cast<i32>(i);
  }
  const auto move = [&](online::Figure& figure) {
    figure.intoBones = into;
    for (online::FigureVertex& v : figure.vertices) {
      std::array<std::pair<float, u8>, 6> pulls{};
      size_t count = 0;
      const auto pull = [&](i32 bone, float share) {
        for (size_t i = 0; i < count; ++i) {
          if (pulls[i].second == bone) return void(pulls[i].first += share);
        }
        if (share > 0.0f) pulls[count++] = {share, static_cast<u8>(bone)};
      };
      for (size_t i = 0; i < v.bones.size(); ++i) {
        if (!(v.shares[i] > 0.0f)) continue;
        const BodyPart part = partOf[v.bones[i]];
        const i32 one = first[static_cast<size_t>(part)], two = second[static_cast<size_t>(part)];
        float over = 0.0f;
        if (two >= 0) {
          constexpr float kBlend = 0.3f;  // of the bone's length, around where the second begins
          const Vec3 from = of(part).place, way = of(bones[static_cast<size_t>(two)].known->towards).place - from;
          const float at = online::Dot(v.position - from, way) / std::max(online::Dot(way, way), 1e-6f);
          over = std::clamp((at - along[static_cast<size_t>(two)]) / kBlend + 0.5f, 0.0f, 1.0f);
        }
        pull(one, v.shares[i] * (1.0f - over));
        if (two >= 0) pull(two, v.shares[i] * over);
      }
      std::stable_sort(pulls.begin(), pulls.begin() + static_cast<ptrdiff_t>(count), [](const auto& a, const auto& b) { return a.first > b.first; });
      count = std::min(count, v.shares.size());
      float sum = 0.0f;
      for (size_t i = 0; i < count; ++i) sum += pulls[i].first;
      v.bones = {}, v.shares = {sum > 0.0f ? 0.0f : 1.0f, 0.0f, 0.0f};
      for (size_t i = 0; i < count && sum > 0.0f; ++i) v.bones[i] = pulls[i].second, v.shares[i] = pulls[i].first / sum;
    }
  };
  move(character.figure);
  for (online::Figure& figure : character.simpler) move(figure);
  character.anatomy.bones.clear();  // these are this game's now
  return MendSkeleton(skeleton, error) && online::ValidFigure(character.figure, error);
}

bool AdaptGuestCharacter(const std::string& filesDir, online::Character& character, std::string* error) {
  const std::string_view key = character.Key();
  const auto& all = games::ssx3::EventCharacters();
  const auto same = std::find_if(all.begin(), all.end(), [&](const auto& c) { return !key.empty() && key == c.artKey; });
  const bool here = same != all.end();
  // Who was made of one of this game's riders is that one with what they chose, such as their special tricks.
  const std::string_view wears = online::ContentGame(character.as) == "ssx3" ? std::string_view(character.wears) : std::string_view();
  RidersBones bones;
  if (!ReadBones(filesDir, here ? key : std::string_view("mac"), wears, bones, error) || !PutOnBones(bones.skeleton, character, error)) return false;
  bones.build.size = character.anatomy.size;
  bones.build.goofy = character.anatomy.goofy;
  bones.build.voice = here ? same->id : kNobodysVoice;
  character.moves = MovesFor(filesDir, std::move(bones.skeleton), bones.build, error);
  return character.moves != nullptr;
}

}  // namespace ssx::online::ssx3
