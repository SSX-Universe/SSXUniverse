#include "guest_riders.h"

#include "riders.h"
#include "ssx/core/log.h"
#include "ssx/games/tricky/events.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

namespace ssx::online::tricky {
namespace {

using online::BodyPart;
using online::Placement;
using online::Vec3;

constexpr float kMetres = 0.01f;
constexpr u8 kBody = 0, kBoard = 1;     // tModelPartId
constexpr size_t kStartPosition = 0x18;  // tAnimJoint
constexpr size_t kParts = static_cast<size_t>(BodyPart::Count);

Placement Inverse(const Placement& p) {
  Placement out{{p.x.x, p.y.x, p.z.x}, {p.x.y, p.y.y, p.z.y}, {p.x.z, p.y.z, p.z.z}, {}};
  out.offset = out.Direction(p.offset) * -1.0f;
  return out;
}

Vec3 Unit(Vec3 v) {
  const float length = online::Length(v);
  return length > 1e-6f ? v * (1.0f / length) : Vec3{};
}

// `p` turned the short way so that `from` becomes `to`, both of unit length.
Placement Swung(const Placement& p, Vec3 from, Vec3 to) {
  const Vec3 axis = online::Cross(from, to);
  const float cosine = online::Dot(from, to);
  if (cosine < -0.999f || !(online::Length(from) > 0.5f && online::Length(to) > 0.5f)) return p;
  const auto turn = [&](Vec3 v) { return v * cosine + online::Cross(axis, v) + axis * (online::Dot(axis, v) / (1.0f + cosine)); };
  return {turn(p.x), turn(p.y), turn(p.z), p.offset};
}

// Limbs: which part comes next along them. The rest of the body is turned as this game's where they stand upright.
constexpr std::pair<BodyPart, BodyPart> kLimbs[] = {
    {BodyPart::LeftCollar, BodyPart::LeftUpperArm},    {BodyPart::LeftUpperArm, BodyPart::LeftForearm},    {BodyPart::LeftForearm, BodyPart::LeftHand},
    {BodyPart::RightCollar, BodyPart::RightUpperArm},  {BodyPart::RightUpperArm, BodyPart::RightForearm},  {BodyPart::RightForearm, BodyPart::RightHand},
    {BodyPart::LeftThigh, BodyPart::LeftCalf},         {BodyPart::LeftCalf, BodyPart::LeftFoot},           {BodyPart::RightThigh, BodyPart::RightCalf},
    {BodyPart::RightCalf, BodyPart::RightFoot}};

using Places = std::array<Placement, kParts>;

Places PlacesOf(const online::Character& c) {
  Places out;
  for (size_t i = 0; i < c.anatomy.bones.size(); ++i) out[static_cast<size_t>(c.anatomy.bones[i].part)] = Inverse(c.figure.intoBones[i]);
  return out;
}

// How far down their boots go, as they are modelled: the lowest of what their feet pull along.
float SoleOf(const online::Character& c, const Places& places) {
  float sole = std::min(places[static_cast<size_t>(BodyPart::LeftFoot)].offset.z, places[static_cast<size_t>(BodyPart::RightFoot)].offset.z);
  for (const online::FigureVertex& v : c.figure.vertices) {
    const BodyPart part = c.anatomy.bones[v.bones[0]].part;
    if ((part == BodyPart::LeftFoot || part == BodyPart::RightFoot) && v.shares[0] > 0.5f) sole = std::min(sole, v.position.z);
  }
  return sole;
}

// How high over its joint the top of their board is, between their feet.
float DeckOf(const online::Character& c, const Places& places) {
  const Vec3 left = places[static_cast<size_t>(BodyPart::LeftFoot)].offset, right = places[static_cast<size_t>(BodyPart::RightFoot)].offset;
  const float joint = places[static_cast<size_t>(BodyPart::Board)].offset.z;
  std::optional<float> top;
  for (const online::FigurePart& p : c.figure.parts) {
    for (u32 i = 0; p.underfoot && !p.binding && i < p.indexCount; ++i) {
      const Vec3 v = c.figure.vertices[c.figure.indices[p.firstIndex + i]].position;
      if (std::abs(v.x - (left.x + right.x) * 0.5f) < 0.4f) top = std::max(top.value_or(v.z), v.z);  // m: short of where its ends bend up
    }
  }
  return top.value_or(joint) - joint;
}

}  // namespace

bool PutOnJoints(const online::Character& host, RiderJoints& joints, online::Character& guest, std::string* error) {
  if (guest.anatomy.bones.empty()) {
    if (error) *error = "their game doesn't say what their bones are";
    return false;
  }
  if (!online::ValidAnatomy(guest.anatomy, guest.figure, error) || !online::ValidAnatomy(host.anatomy, host.figure, error)) return false;
  const Places ours = PlacesOf(host), theirs = PlacesOf(guest);
  const auto at = [](const Places& p, BodyPart part) -> const Placement& { return p[static_cast<size_t>(part)]; };

  // Where this game's joints are on them, as they are modelled.
  Places on = ours;
  for (size_t i = 0; i < kParts; ++i) on[i].offset = theirs[i].offset;
  for (const auto& [part, next] : kLimbs) {
    const Placement& rest = at(ours, part);
    // A bone lies along its first axis, which is how the game bends legs (solveTwoBoneIK).
    const Vec3 way = Unit(at(ours, next).offset - rest.offset), axis = online::Dot(way, rest.x) > 0.9f ? rest.x : way;
    on[static_cast<size_t>(part)] = Swung(on[static_cast<size_t>(part)], axis, Unit(at(theirs, next).offset - at(theirs, part).offset));
  }
  for (const auto& [hand, arm, wrist] : {std::array{BodyPart::LeftHand, BodyPart::LeftForearm, BodyPart::LeftHand}, std::array{BodyPart::RightHand, BodyPart::RightForearm, BodyPart::RightHand}}) {
    // Hands go on as the arm goes.
    on[static_cast<size_t>(hand)] = Swung(on[static_cast<size_t>(hand)], Unit(at(ours, wrist).offset - at(ours, arm).offset), Unit(at(theirs, wrist).offset - at(theirs, arm).offset));
  }

  // Their boots are to be on the board, where the game's animations have those of its own rider. So whose legs are longer has
  // the hips' joint as much lower in the body, and whose ankles are higher over the soles stands as much higher, as does who
  // brought a board that is higher over its joint.
  constexpr float kMostOff = 0.3f;
  const float ourSole = SoleOf(host, ours), theirSole = SoleOf(guest, theirs), ankles = (at(theirs, BodyPart::LeftFoot).offset.z - theirSole) - (at(ours, BodyPart::LeftFoot).offset.z - ourSole);
  const float legs = (at(theirs, BodyPart::Hips).offset.z - theirSole) - (at(ours, BodyPart::Hips).offset.z - ourSole);
  on[static_cast<size_t>(BodyPart::Hips)].offset.z -= std::clamp(legs, -kMostOff, kMostOff);
  const float deck = DeckOf(guest, theirs) - DeckOf(host, ours);
  const Vec3 higher = Inverse({at(ours, BodyPart::Board).x, at(ours, BodyPart::Board).y, at(ours, BodyPart::Board).z, {}}).Point({0, 0, std::clamp(ankles + deck, -kMostOff, kMostOff) / kMetres});

  // Only the body and the board: what else hangs on somebody goes along with those. A figure keeps its own shapes, which
  // nothing bends here.
  std::vector<Placement> into, places;
  std::array<i32, kParts> bone;
  bone.fill(-1);
  std::vector<RiderJoints::Part> parts;
  for (const RiderJoints::Part& from : joints.parts) {
    if (from.id != kBody && from.id != kBoard) continue;
    RiderJoints::Part& part = parts.emplace_back(from);
    part.firstBone = into.size(), part.firstShape = part.shapes = 0;
    for (size_t i = 0; part.id == kBoard && i < std::min<size_t>(part.spots.size(), 2); ++i) part.spots[i].place = part.spots[i].place + higher;  // where the feet stand
    for (size_t j = 0; j < part.joints.size(); ++j) {
      const size_t was = from.firstBone + j;
      if (was >= host.anatomy.bones.size()) return false;
      const BodyPart known = host.anatomy.bones[was].part;
      i32& parent = part.parents[j];
      if (parent >= 0) parent = parent - static_cast<i32>(from.firstBone) + static_cast<i32>(part.firstBone);
      if (parent >= static_cast<i32>(into.size())) return false;
      const Placement rest = Inverse(host.figure.intoBones[was]);
      const Placement place = known != BodyPart::Other ? on[static_cast<size_t>(known)]
                              : parent >= 0 ? online::Combine(online::Combine(rest, host.figure.intoBones[static_cast<size_t>(host.anatomy.bones[was].parent)]), places[static_cast<size_t>(parent)])
                                            : rest;
      if (known != BodyPart::Other) bone[static_cast<size_t>(known)] = static_cast<i32>(into.size());
      if (parent >= 0) {
        const Vec3 offset = Inverse(places[static_cast<size_t>(parent)]).Point(place.offset) * (1.0f / kMetres);
        std::memcpy(part.joints[j].data() + kStartPosition, &offset, sizeof(float) * 3);
      }
      places.push_back(place);
      into.push_back(Inverse(place));
    }
  }
  if (!std::all_of(bone.begin() + 1, bone.end(), [](i32 b) { return b >= 0; })) {
    if (error) *error = "this game's rider lacks a joint";
    return false;
  }

  std::vector<u8> to(guest.anatomy.bones.size());
  for (size_t i = 0; i < to.size(); ++i) {
    size_t from = i;
    while (guest.anatomy.bones[from].part == BodyPart::Other && guest.anatomy.bones[from].parent >= 0) from = static_cast<size_t>(guest.anatomy.bones[from].parent);
    const BodyPart part = guest.anatomy.bones[from].part;
    to[i] = static_cast<u8>(bone[static_cast<size_t>(part == BodyPart::Other ? BodyPart::Hips : part)]);
  }
  const auto move = [&](online::Figure& figure) {
    figure.intoBones = into;
    for (online::FigureVertex& v : figure.vertices) {
      for (u8& b : v.bones) b = to[b];
    }
  };
  move(guest.figure);
  for (online::Figure& figure : guest.simpler) move(figure);
  joints.parts = std::move(parts);
  joints.bones = into.size(), joints.shapes = 0;
  joints.head = static_cast<size_t>(bone[static_cast<size_t>(BodyPart::Head)]), joints.board = static_cast<size_t>(bone[static_cast<size_t>(BodyPart::Board)]);
  joints.clips.clear();
  joints.size = guest.anatomy.size, joints.goofy = guest.anatomy.goofy;
  guest.anatomy.bones.clear();  // these are this game's now
  return online::ValidFigure(guest.figure, error);
}

bool AdaptGuestCharacter(const std::string& filesDir, online::Character& character, std::string* error) {
  const std::string_view key = std::string_view(character.id).substr(std::min(character.id.rfind('/') + 1, character.id.size()));
  // Whom somebody rides and sounds like who isn't in this game.
  constexpr std::pair<std::string_view, std::string_view> kAlike[] = {
      {"allegra", "marisol"}, {"griff", "eddie"}, {"nate", "brodi"}, {"viggo", "jp"}, {"svelteluther", "luther"}, {"marty", "eddie"}, {"hiro", "moby"}, {"jurgen", "jp"}, {"bunnysan", "kaori"},
      // Those of SSX (2000) whom nobody can be there, by their build.
      {"m_npc4", "eddie"}, {"m_npc5", "brodi"}, {"m_npc6", "eddie"}, {"m_npc7", "brodi"}, {"m_npc8", "luther"}, {"m_npc9", "moby"}, {"m_npc10", "luther"},
      {"f_npc1", "kaori"}, {"f_npc2", "kaori"}, {"f_npc3", "zoe"}, {"f_npc4", "zoe"}, {"f_npc5", "marisol"}, {"f_npc6", "elise"}};
  std::string_view as = "mac";
  for (const auto& [who, like] : kAlike) as = key == who ? like : as;
  for (const games::tricky::EventCharacter& c : games::tricky::EventCharacters()) as = key == c.artKey ? std::string_view(c.artKey) : as;
  online::Character host;
  if (!LoadRider(filesDir, as, {}, host, error)) return false;
  auto joints = std::make_shared<RiderJoints>(static_cast<const RiderJoints&>(*host.moves));
  // On a board of the type that they brought, as good as the best of it that this game's rider has.
  const auto type = std::find_if(std::begin(kBoardTypes), std::end(kBoardTypes), [&](const auto& t) { return character.boardType == t.first; });
  if (const std::optional<RiderFacts> facts = type != std::end(kBoardTypes) ? FactsOf(filesDir, as) : std::nullopt) {
    const int number = static_cast<int>(type - std::begin(kBoardTypes));
    joints->rides = online::BoardLike(BoardsOf(*facts), number), joints->kind = number;
  }
  log::Debug("SSX Tricky: {} rides like {}, {}", character.name, host.name, type != std::end(kBoardTypes) ? std::format("on their own type of board, {}, as good as board {}", type->second, joints->rides + 1) : "on that rider's first board");
  if (!PutOnJoints(host, *joints, character, error)) return false;
  character.moves = std::move(joints);
  return true;
}

}  // namespace ssx::online::tricky
