#include "animator.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ssx::online::ssx3 {
namespace {

using online::Cross;
using online::Dot;
using online::Length;
using online::Normalised;
using online::Vec3;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr size_t kMostChannels = 255;

// The game's names for them, in Anim's order.
constexpr std::array<const char*, static_cast<size_t>(Anim::Count)> kNames{
    "RNORM_FWD_CYC", "RCROUCH_FWD_CYC", "RCROUCHSLOW_FWD_CYC", "RFAST_FWD_CYC", "RAIR_NORM_CYC", "RAIR_CROUCH_CYC", "R_BRAKE_FWD_CYC",
    "R_BRAKE_TS_STOP_CYC", "R_BRAKE_HS_STOP_CYC", "RICE_FWD_CYC", "RICECROUCH_FWD_CYC",
    "G_GATEROCK", "FL_CRUISE_INTO_STAND", "FL_STAND_CYC",
    "RNORM_BOB_HS_1_CYC", "RNORM_BOB_TS_1_CYC",
    "R_SWITCH", "R_GET_GOING",
    "B_FROM_BEHIND", "B_FROM_FRONT", "B_FROM_TS", "B_HARD_FROM_TS", "B_FROM_HS", "B_HARD_FROM_HS",
    "L_NORMAL", "L_MEDIUM", "L_HARD", "L_SWITCH", "L_SWITCH_HARD",
    "PW_JUMP", "A_INTO_AIR", "A_CYC_1",
    "WH_GRND_FROM_LEFT_TO_ROLL_RIGHT_SIDE", "WH_GRND_FROM_RIGHT_TO_ROLL_LEFT_SIDE", "WH_GRND_FROM_BACK_TO_ROLL_FWD",
    "WH_GRND_FROM_BACK_TO_FWD_FACE_DOWN", "WH_GRND_FROM_FRONT_LOW_TO_CARTWHEEL_FWD", "WH_GRND_FROM_FRONT_TO_CARTWHEEL_BWD",
    "WH_GRND_FROM_FRONT_TO_FWD_FACE_UP", "WH_GRND_FROM_FRONT_TO_BWD_FACE_UP", "WH_GRND_FROM_FRONT_TO_ROLL_BWD",
    "WH_GRND_FROM_FRONT_TO_BWD_FACE_DOWN",
    "WH_AIR_FROM_LEFT_TO_ROLL_RIGHT_SIDE", "WH_AIR_FROM_RIGHT_TO_ROLL_LEFT_SIDE", "WH_AIR_FROM_BACK_TO_ROLL_FWD",
    "WH_AIR_FROM_BACK_TO_FWD_FACE_DOWN", "WH_AIR_FROM_FRONT_LOW_TO_CARTWHEEL_FWD", "WH_AIR_FROM_FRONT_TO_CARTWHEEL_BWD",
    "WH_AIR_FROM_FRONT_TO_FWD_FACE_UP", "WH_AIR_FROM_FRONT_TO_BWD_FACE_UP", "WH_AIR_FROM_FRONT_TO_ROLL_BWD",
    "WH_AIR_FROM_FRONT_TO_BWD_FACE_DOWN",
    "WH_LAND_ON_HEAD_TO_ROLL_FWD", "WH_LAND_ON_FACE_TO_FWD_FACE_DOWN", "WH_LAND_ON_BACK_TO_FWD_FACE_UP",
    "WH_LAND_ON_LEFT_TO_ROLL_LEFT_SIDE", "WH_LAND_ON_RIGHT_TO_ROLL_RIGHT_SIDE",
    "WG_ROLL_RIGHT_SIDE", "WG_ROLL_LEFT_SIDE", "WG_ROLL_FWD", "WG_ROLL_BWD", "WG_CARTWHEEL_FWD", "WG_CARTWHEEL_BWD", "WG_FWD_FACE_DOWN",
    "WG_BWD_FACE_DOWN", "WG_FWD_FACE_UP", "WG_BWD_FACE_UP",
    "WA_ROLL_RIGHT_SIDE", "WA_ROLL_LEFT_SIDE", "WA_ROLL_FWD", "WA_ROLL_BWD", "WA_CARTWHEEL_FWD", "WA_CARTWHEEL_BWD", "WA_FWD_FACE_DOWN",
    "WA_BWD_FACE_DOWN", "WA_FWD_FACE_UP", "WA_BWD_FACE_UP",
    "WGR_FROM_ROLL_RIGHT_SIDE", "WGR_FROM_ROLL_LEFT_SIDE", "WGR_FROM_ROLL_FWD", "WGR_FROM_ROLL_BWD", "WGR_FROM_CARTWHEEL_FWD",
    "WGR_FROM_CARTWHEEL_BWD", "WGR_FROM_FWD_FACE_DOWN", "WGR_FROM_BWD_FACE_DOWN", "WGR_FROM_FWD_FACE_UP", "WGR_FROM_BWD_FACE_UP",
    "WAR_FROM_ROLL_RIGHT_SIDE", "WAR_FROM_ROLL_LEFT_SIDE", "WAR_FROM_ROLL_FWD", "WAR_FROM_ROLL_BWD", "WAR_FROM_CARTWHEEL_FWD",
    "WAR_FROM_CARTWHEEL_BWD", "WAR_FROM_FWD_FACE_DOWN", "WAR_FROM_BWD_FACE_DOWN", "WAR_FROM_FWD_FACE_UP", "WAR_FROM_BWD_FACE_UP",
    "WGI_FWD_FACE_DOWN", "WGI_BWD_FACE_DOWN", "WGI_FWD_FACE_UP", "WGI_BWD_FACE_UP",
    "WS_FWD_FACE_DOWN",
    "RS_FWD_CYC", "RSFS_FWD_CYC", "RSBS_FWD_CYC", "L_RS_NORMAL", "L_RSFS_NORMAL", "L_RSBS_NORMAL",
    "RSREG_INTO_FS", "RSREG_INTO_BS", "RSFS_INTO_REG", "RSBS_INTO_REG", "RSFAKIE_INTO_FS", "RSFAKIE_INTO_BS",
    "PW_SPIN_FS", "PW_RODEO_FS", "PW_FLIP_BWD", "PW_RODEO_BS", "PW_MISTY_FS", "PW_FLIP_FWD", "PW_MISTY_BS", "PW_SPIN_BS",
    "A_INTO_SPIN_FS", "A_INTO_RODEO_FS", "A_INTO_FLIP_BWD", "A_INTO_RODEO_BS", "A_INTO_MISTY_FS", "A_INTO_FLIP_FWD", "A_INTO_MISTY_BS",
    "A_INTO_SPIN_BS",
    "A_SPIN_FS_CYC", "A_RODEO_FS_CYC", "A_FLIP_BWD_CYC", "A_RODEO_BS_CYC", "A_MISTY_FS_CYC", "A_FLIP_FWD_CYC", "A_MISTY_BS_CYC",
    "A_SPIN_BS_CYC",
    "A_OUTOF_SPIN_FS", "A_OUTOF_RODEO_FS", "A_OUTOF_FLIP_BWD", "A_OUTOF_RODEO_BS", "A_OUTOF_MISTY_FS", "A_OUTOF_FLIP_FWD",
    "A_OUTOF_MISTY_BS", "A_OUTOF_SPIN_BS",
    "PW_RS_SPIN_FS", "PW_RS_SPIN_BS", "PW_RS_FLIP_BWD", "PW_RS_FLIP_FWD",
    "PW_RSFS", "PW_RSFS_SPIN_FS", "PW_RSFS_SPIN_BS", "PW_RSFS_FLIP_BWD", "PW_RSFS_FLIP_FWD",
    "PW_RSBS", "PW_RSBS_SPIN_FS", "PW_RSBS_SPIN_BS", "PW_RSBS_FLIP_BWD", "PW_RSBS_FLIP_FWD",
    "A_INTO_RSFS_AIR", "A_INTO_RSFS_SPIN_FS", "A_INTO_RSFS_SPIN_BS", "A_INTO_RSFS_FLIP_BWD", "A_INTO_RSFS_FLIP_FWD",
    "A_INTO_RSBS_AIR", "A_INTO_RSBS_SPIN_FS", "A_INTO_RSBS_SPIN_BS", "A_INTO_RSBS_FLIP_BWD", "A_INTO_RSBS_FLIP_FWD",
    "AADJ_INTO_ROT_L", "AADJ_INTO_ROT_BWDL", "AADJ_INTO_ROT_BWD", "AADJ_INTO_ROT_BWDR", "AADJ_INTO_ROT_FWDL", "AADJ_INTO_ROT_FWD",
    "AADJ_INTO_ROT_FWDR", "AADJ_INTO_ROT_R",
    "A_OUTOF_AIR", "A_SWITCH", "L_SPIN_180_CCW", "L_SPIN_180_CW", "WH_LAND_TILT_FWD_TO_FWD_FACE_DOWN", "WH_LAND_TILT_BWD_TO_BWD_FACE_DOWN",
    "WH_LAND_ON_FEET_TO_BWD_FACE_UP", "WH_LAND_ON_FEET_TO_FWD_FACE_DOWN", "WH_LAND_ON_FEET_TO_CARTWHEEL_FWD",
    "G_METHOD", "G_MUTE", "G_STALEFISH", "G_INDY", "G_NOSE_GRAB", "G_MELANCHOLY", "G_STIFFY", "G_LEIN", "G_SWISS_CHEESE", "G_TAIL_GRAB",
    "G_STALEMASKY", "G_SEATBELT", "G_CHICKEN_SALAD", "G_SPAGHETTI", "G_SHIFTY",
    "TW_METHOD", "TW_MUTE", "TW_STALEFISH", "TW_INDY", "TW_NOSE_GRAB", "TW_MELANCHOLY", "TW_STIFFY", "TW_LEIN", "TW_SWISS_CHEESE",
    "TW_TAIL_GRAB", "TW_STALEMASKY", "TW_SEATBELT", "TW_CHICKEN_SALAD", "TW_SPAGHETTI", "TW_SHIFTY",
    "UBER_INDY_1_L1", "UBER_INDY_1_L2", "UBER_INDY_1_L3", "UBER_INDY_2_L1", "UBER_INDY_2_L2", "UBER_INDY_2_L3", "UBER_METHOD_1_L1",
    "UBER_METHOD_1_L2", "UBER_METHOD_1_L3", "UBER_METHOD_2_L1", "UBER_METHOD_2_L2", "UBER_METHOD_2_L3", "UBER_MUTE_1_L1", "UBER_MUTE_1_L2",
    "UBER_MUTE_1_L3", "UBER_MUTE_2_L1", "UBER_MUTE_2_L2", "UBER_MUTE_2_L3", "UBER_STALEFISH_1_L1", "UBER_STALEFISH_1_L2", "UBER_STALEFISH_1_L3",
    "UBER_STALEFISH_2_L1", "UBER_STALEFISH_2_L2", "UBER_STALEFISH_2_L3", "UBER_NOSEGRAB_1_L1", "UBER_NOSEGRAB_1_L2", "UBER_NOSEGRAB_1_L3",
    "UBER_NOSEGRAB_2_L1", "UBER_NOSEGRAB_2_L2", "UBER_NOSEGRAB_2_L3", "UBER_TAILGRAB_1_L1", "UBER_TAILGRAB_1_L2", "UBER_TAILGRAB_1_L3",
    "UBER_TAILGRAB_2_L1", "UBER_TAILGRAB_2_L2", "UBER_TAILGRAB_2_L3", "UBER_TAIL_MAC", "UBER_TAIL_GROMMET", "UBER_TAIL_ELISE", "UBER_TAIL_KAORI",
    "UBER_TAIL_PSYMON", "UBER_NOSE_DEITER", "UBER_NOSE_MOBY", "UBER_NOSE_AERIEL", "UBER_NOSE_ROCO", "UBER_NOSE_ZOE",
    "SH_STOP_CYC", "SH_UP_CYC", "SH_DOWN_CYC", "SH_LEFT_CYC", "SH_RIGHT_CYC", "SH_FWD_CYC", "SH_BWD_CYC",
    "ST_STOP_CYC", "ST_UP_CYC", "ST_DOWN_CYC", "ST_LEFT_CYC", "ST_RIGHT_CYC", "ST_FWD_CYC", "ST_BWD_CYC",
    "SL_STOP_CYC", "SL_UP_CYC", "SL_DOWN_CYC", "SL_LEFT_CYC", "SL_RIGHT_CYC", "SL_FWD_CYC", "SL_BWD_CYC",
};

// How an animation goes on (the game's update rules).
enum class Goes : u8 { Once, Loops, Held, LeansFive, LeansThree, Brakes, AirCycle, Balances, Tilts };

struct Attributes {
  AnimKind kind = AnimKind::None;
  Goes goes = Goes::Once;
  float blend = 0.1f;        // seconds over which it takes over
  Anim next = Anim::None;    // what comes after it
  bool into = false;         // at once, rather than by a blend
};

// Those on rails and in tricks.
Attributes TrickOf(Anim a) {
  using enum Anim;
  if (a >= Uber) return {AnimKind::Uber, Goes::Once, 0.23f, Air};
  if (a >= Tweak) return {AnimKind::Tweak, Goes::Once, 0.23f, Air};
  if (a >= Grab) return {AnimKind::Grab, Goes::Once, 0.23f, Air};
  if (a >= TiltedFront) return {AnimKind::Hit, Goes::Once, 0.1f};
  if (a >= LandSpinLeft) return {AnimKind::Land, Goes::Once, 0.1f, Cruise};
  if (a == SwitchInAir) return {AnimKind::Air, Goes::Once, 0.23f, Air, true};
  if (a == OutOfAir) return {AnimKind::OutOfAir, Goes::Once, 0.23f};
  if (a >= Adjust) return {AnimKind::Adjust, Goes::Tilts, 0.23f};
  if (a >= FrontInto) {
    const bool back = a >= BackInto;
    const int which = Between(back ? BackInto : FrontInto, a);
    if (which == 0) return {AnimKind::IntoAir, Goes::Once, 0.1f, Air, true};
    const Way way = which == 1 ? Way::SpinFront : which == 2 ? Way::SpinBack : which == 3 && !back ? Way::FlipBack : Way::FlipFront;
    return {AnimKind::IntoAir, Goes::Once, 0.1f, After(TurnWays, static_cast<int>(way)), true};
  }
  if (a == FrontWindUp || a == BackWindUp) return {AnimKind::WindUp, Goes::Loops, 0.23f};
  if (a >= RailWindUp) return {AnimKind::WindUp, Goes::Held, 0.23f};
  if (a >= OutWays) return {AnimKind::OutOfAir, Goes::Once, 0.23f, Air, true};
  if (a >= TurnWays) return {AnimKind::Air, Goes::Loops, 0.23f};
  if (a >= IntoWays) return {AnimKind::IntoAir, Goes::Once, 0.1f, After(TurnWays, Between(IntoWays, a)), true};
  if (a >= WindUpWays) return {AnimKind::WindUp, Goes::Held, 0.23f};
  if (a >= RegularToFront) return {AnimKind::RailSpin, Goes::Once, 0.23f, Rail};
  if (a >= RailLand) return {AnimKind::Land, Goes::Once, 0.1f, After(Rail, Between(RailLand, a))};
  return {AnimKind::Rail, Goes::Balances, 0.23f};
}

// cAIAnimEventMap::AnimPlayAttr, for what is played here.
Attributes Of(Anim a) {
  using enum Anim;
  if (a >= Count) return {};
  if (a >= HairStill) return {AnimKind::Loose, Goes::Loops, 0.23f};
  if (a > Stuck) return TrickOf(a);
  if (a == Stuck) return {AnimKind::Stuck, Goes::Once, 0.0f};
  if (a >= ImpactFaceDown) return {AnimKind::Slide, Goes::Once, 0.1f};
  if (a >= UpRollRight) return {AnimKind::GetUp, Goes::Once, 0.0f};
  if (a >= GroundRollRight) {
    const int way = Between(GroundRollRight, a) % 10;
    return {way < 6 ? AnimKind::Roll : AnimKind::Slide, Goes::Loops, 0.23f};
  }
  if (a >= HitLeft) return {AnimKind::Hit, Goes::Once, 0.1f};
  if (a == Air) return {AnimKind::Air, Goes::AirCycle, 0.23f};
  if (a == IntoAir) return {AnimKind::IntoAir, Goes::Once, 0.1f, Air, true};
  if (a == WindUp) return {AnimKind::WindUp, Goes::Loops, 0.23f};
  if (a >= Land) return {AnimKind::Land, Goes::Once, 0.1f, Cruise};
  if (a >= BumpBehind) return {AnimKind::Bump, Goes::Once, 0.1f};
  if (a >= ChangeFakie) return {AnimKind::Cruise, Goes::Once, 0.23f, Cruise, true};
  if (a >= BobbleHeels) return {AnimKind::Bobble, Goes::Once, 0.1f, Cruise};
  if (a == GateRock) return {AnimKind::Cruise, Goes::Held, 0.23f};  // SetPart says where in it
  if (a == IntoStand) return {AnimKind::Cruise, Goes::Once, 0.23f, Stand};
  if (a == Stand) return {AnimKind::Cruise, Goes::Loops, 0.23f};
  if (a == CrouchSlow || a == AirCruise || a == AirCrouch) return {AnimKind::Cruise, Goes::LeansThree, 0.23f};
  if (a == Brake) return {AnimKind::Cruise, Goes::Brakes, 0.23f};
  if (a == BrakeStopToes || a == BrakeStopHeels) return {AnimKind::Cruise, Goes::Loops, 0.4f};
  return {AnimKind::Cruise, Goes::LeansFive, 0.23f};
}

Animator::Layer LayerOf(Anim a) {
  return a >= Anim::LegsStill ? Animator::Legs : a >= Anim::TopStill ? Animator::Top : a >= Anim::HairStill ? Animator::Hair : Animator::Body;
}

// A rotation from three numbers (DecodeQuat): whole quarter turns in each, and how much of one is left over.
Quat Rotation(const float* from) {
  std::array<float, 3> a, b;
  for (size_t k = 0; k < 3; ++k) {
    const float f = std::clamp(from[k], -1e6f, 1e6f);
    const int n = static_cast<int>(f) - (f <= 0.0f ? 1 : 0);
    const float u = f - static_cast<float>(n >> 1) * 2.0f, s = (u - 2.0f) * u;
    a[k] = (n & 2) != 0 ? s : -s;
    const float root = std::sqrt(std::abs(1.0f - s * s));
    b[k] = ((n + 1) & 2) == 0 ? root : -root;
  }
  return {b[0], a[0] * a[1] * b[2], a[0] * b[1], a[0] * a[1] * a[2]};
}

Quat Mirrored(const Quat& q, const std::array<u8, 4>& picks) {
  const std::array<float, 4> parts{q.x, q.y, q.z, q.w};
  const auto pick = [&](size_t i) { return picks[i] < 4 ? parts[picks[i]] : -parts[picks[i] - 4u]; };
  return {pick(0), pick(1), pick(2), pick(3)};
}

// What a bone's channels say about it.
Pose FromChannels(const Bone& bone, std::span<const float> channels, bool mirrored, const Pose& offset) {
  Pose p = bone.rest;
  size_t at = mirrored ? bone.mirrorChannel : bone.channel;
  if (bone.moves && at + 3 <= channels.size()) {
    p.place = {channels[at], channels[at + 1], channels[at + 2]};
    at += 3;
    if (mirrored) p.place = {p.place.x * bone.mirrorPlace.x, p.place.y * bone.mirrorPlace.y, p.place.z * bone.mirrorPlace.z};
    if (bone.rider) p.place = offset.Point(p.place);
  }
  if (bone.turns && at + 3 <= channels.size()) {
    p.turn = Rotation(&channels[at]);
    if (mirrored) p.turn = Mirrored(p.turn, bone.mirrorTurn);
    if (bone.rider) p.turn = offset.turn * p.turn;
  }
  return p;
}

bool Same(const Pose& a, const Pose& b) {
  return a.place == b.place && a.turn.x == b.turn.x && a.turn.y == b.turn.y && a.turn.z == b.turn.z && a.turn.w == b.turn.w;
}

Quat HalfTurn() { return Quat::About({0, 0, 1}, -kPi); }

}  // namespace

AnimKind KindOf(Anim anim) { return Of(anim).kind; }

void Animator::Reset(bool fakie) {
  for (Playing& playing : layers_) playing.clear();
  now_.fill(Anim::None);
  mirrored_ = fakie;
  offset_ = {fakie ? HalfTurn() : Quat{}, {}};
}

void Animator::SetTrack(Track& track, i32 clip) const {
  if (!track.on) track = {.on = true};
  track.clip = clip;
  track.length = moves_.clips.Length(clip);
}

void Animator::Play(Anim anim) { Start(LayerOf(anim), anim); }

// cRiderAnimBase::onInput
void Animator::Start(Layer layer, Anim anim) {
  const Attributes a = Of(anim);
  const std::vector<i32>& clips = moves_.clipsOf[static_cast<size_t>(anim)];
  Playing& playing = layers_[layer];
  if (a.blend == 0.0f) playing.clear();
  now_[layer] = anim;
  Sequence s{.anim = anim, .offset = offset_, .mirrored = mirrored_};
  if (layer != Body) s.offset = {};
  SetTrack(s.tracks[0], clips.empty() ? -1 : clips[played_++ % clips.size()]);
  s.tracks[0].loops = a.goes == Goes::Loops;
  s.follows = a.next != Anim::None;
  if (!playing.empty()) {
    const bool led = a.goes != Goes::Once && a.goes != Goes::Loops && a.goes != Goes::Held && a.goes != Goes::Tilts;
    size_t match = playing.size();
    for (size_t i = 0; i < playing.size(); ++i) {
      Sequence& old = playing[i];
      old.follows = false;
      if (old.target != 0.0f || old.fade == 0.0f || a.blend < old.fade) old.fade = a.blend;
      old.target = 0.0f;
      old.leaves = true;
      if (old.anim == anim && old.mirrored == s.mirrored && Same(old.offset, s.offset) && (led || old.tracks[0].clip == s.tracks[0].clip)) match = i;
    }
    s.weight = 0.0f;
    s.fade = a.blend;
    if (match < playing.size()) {  // the same one is still fading out: go on with it
      s.tracks = playing[match].tracks;
      s.weight = playing[match].weight;
      s.fade = a.blend * (1.0f - s.weight);
      playing.erase(playing.begin() + static_cast<std::ptrdiff_t>(match));
    }
  }
  playing.insert(playing.begin(), s);
}

float Animator::Part() const {
  if (layers_[Body].empty()) return 1.0f;
  const Track& t = layers_[Body].front().tracks[0];
  return t.length > 0.0f ? t.time / t.length : 1.0f;
}

float Animator::Length() const { return layers_[Body].empty() ? 0.0f : layers_[Body].front().tracks[0].length; }

float Animator::LengthOf(Anim anim) const {
  const std::vector<i32>& clips = moves_.clipsOf[static_cast<size_t>(anim)];
  return clips.empty() ? 0.0f : moves_.clips.Length(clips[0]);
}

void Animator::SetPart(float part) {
  if (!layers_[Body].empty()) layers_[Body].front().tracks[0].time = part * Length();
}

bool Animator::Passed(size_t mark) const {
  if (layers_[Body].empty()) return false;
  const Track& t = layers_[Body].front().tracks[0];
  const float at = moves_.clips.Mark(t.clip, mark);
  return at >= 0.0f && t.time >= at;
}

void Animator::SetSpeed(Layer layer, float speed) {
  if (!layers_[layer].empty()) layers_[layer].front().speed = speed;
}

void Animator::MoveRoot(const Pose& by) {
  const Pose back = by.Inverse();
  for (Sequence& s : layers_[Body]) s.offset = back * s.offset;
}

void Animator::Face(bool mirrored, float heading) {
  mirrored_ = mirrored;
  offset_ = {Quat::About({0, 0, 1}, -heading), {}};
}

void Animator::Turned(float heading) { MoveRoot({Quat::About({0, 0, 1}, heading), {}}); }

void Animator::TurnRound(bool fakie) {
  MoveRoot({HalfTurn().Inverse(), {}});
  mirrored_ = fakie;
  offset_ = {fakie ? HalfTurn() : Quat{}, {}};
}

Pose Animator::RootOf(Anim anim) const {
  const std::vector<i32>& clips = moves_.clipsOf[static_cast<size_t>(anim)];
  if (clips.empty() || moves_.hips < 0) return {};
  std::array<float, kMostChannels> channels{};
  for (size_t part = 0; part < moves_.clips.Parts(clips[0]); ++part) {
    if (moves_.clips.PartId(clips[0], part) != kBodyPart) continue;
    const size_t count = moves_.clips.Sample(clips[0], part, 0.0f, channels);
    return FromChannels(moves_.skeleton.bones[static_cast<size_t>(moves_.hips)], std::span(channels).first(count), mirrored_, offset_);
  }
  return {};
}

// cAnimSequence::updateSubAnim
void Animator::Advance(Track& track, float seconds, Sequence& of) {
  const float time = track.time + seconds;
  of.ended = time <= 0.0f || time >= track.length;
  if (!track.loops) {
    track.time = std::clamp(time, 0.0f, track.length);
  } else {
    if (time == 0.0f) of.ended = false;
    track.time = track.length > 0.0f ? time - track.length * std::floor(time / track.length) : 0.0f;
  }
}

// cAnimSequence::updateWeight. True once it is gone.
bool Animator::Fade(Sequence& s, float seconds) {
  if (s.fade == 0.0f) return s.leaves;
  if (s.fade <= seconds) {
    s.weight = s.target;
    s.fade = 0.0f;
    return s.leaves;
  }
  s.weight += seconds / s.fade * (s.target - s.weight);
  s.fade -= seconds;
  return false;
}

// cRiderAnim::update3Cycle
void Animator::Three(Sequence& s, float seconds, const std::array<i32, 3>& clips, float value) {
  Track &middle = s.tracks[0], &side = s.tracks[1];
  SetTrack(middle, clips[1]);
  SetTrack(side, value > 0.0f ? clips[2] : clips[0]);
  side.weight = std::min(std::abs(value), 1.0f);
  middle.weight = 1.0f - side.weight;
  middle.loops = true;
  Advance(middle, seconds, s);
  side.time = middle.length > 0.0f ? middle.time / middle.length * side.length : 0.0f;
}

// cRiderAnim::update5Cycle
void Animator::Five(Sequence& s, float seconds, const std::array<i32, 5>& clips, float value) {
  const float at = (std::clamp(value, -1.0f, 1.0f) + 1.0f) * 2.0f;
  const size_t below = static_cast<size_t>(std::clamp(std::ceil(at) - 1.0f, 0.0f, 3.0f));
  Track &upper = s.tracks[0], &lower = s.tracks[1];
  if (upper.clip != clips[below + 1]) {
    const float part = upper.length > 0.0f ? upper.time / upper.length : 0.0f;
    SetTrack(upper, clips[below + 1]);
    upper.time = upper.length * part;
  }
  SetTrack(lower, clips[below]);
  upper.weight = at - static_cast<float>(below);
  lower.weight = 1.0f - upper.weight;
  upper.loops = true;
  Advance(upper, seconds, s);
  lower.time = upper.length > 0.0f ? upper.time / upper.length * lower.length : 0.0f;
}

// cRiderAnim::updateRule. True once it has faded out.
bool Animator::Update(Sequence& s, float seconds, const Led& led) {
  const float step = seconds * s.speed;
  const RiderMoves& m = moves_;
  switch (Of(s.anim).goes) {
    case Goes::Once:
    case Goes::Loops: Advance(s.tracks[0], step, s); break;
    case Goes::Held:  // the gate's says itself where in it; winding up goes by how far that has come
      if (Of(s.anim).kind == AnimKind::WindUp) s.tracks[0].time = std::clamp(led.wound, 0.0f, 1.0f) * s.tracks[0].length;
      break;
    case Goes::LeansFive:
      Five(s, step, s.anim == Anim::Crouch ? m.crouch : s.anim == Anim::Fast ? m.fast : s.anim == Anim::Ice ? m.ice : s.anim == Anim::CrouchIce ? m.crouchIce : m.cruise, led.lean);
      break;
    case Goes::LeansThree: Three(s, step, s.anim == Anim::CrouchSlow ? m.crouchSlow : s.anim == Anim::AirCrouch ? m.airCrouch : m.air, led.lean); break;
    case Goes::Brakes: Three(s, step, m.brake, led.brake); break;
    case Goes::Balances: Three(s, step, m.rail[static_cast<size_t>(Between(Anim::Rail, s.anim))], led.balance); break;
    case Goes::Tilts: {  // cRiderAnim::onUpdateASYNC_AIR_ADJ
      const float amount = std::clamp(led.tilt, 0.0f, 1.0f);
      SetTrack(s.tracks[1], m.adjust[static_cast<size_t>(Between(Anim::Adjust, s.anim))]);
      s.tracks[1].loops = true;
      s.tracks[1].weight = amount * 0.75f + 0.25f;
      s.tracks[0].weight = 1.0f - s.tracks[1].weight;
      s.tracks[0].time = amount * s.tracks[0].length;
      Advance(s.tracks[1], step, s);
      break;
    }
    case Goes::AirCycle:  // one into the other, which then goes on
      Advance(s.tracks[0], step, s);
      if (!s.tracks[0].loops && s.tracks[0].time >= s.tracks[0].length) {
        s.tracks[0] = {};
        SetTrack(s.tracks[0], m.airLater);
        s.tracks[0].loops = true;
      }
      break;
  }
  return Fade(s, seconds);
}

void Animator::Step(float seconds, const Led& led) {
  for (Playing& playing : layers_) std::erase_if(playing, [&](Sequence& s) { return Update(s, seconds, led); });
  // What comes next (cRiderAnimBase::expireAnimation).
  if (Playing& body = layers_[Body]; !body.empty() && body.front().ended && body.front().follows) {
    const Attributes a = Of(body.front().anim);
    if (a.into) {  // playInto: it takes the other's place, however far that had come
      const Sequence old = body.front();
      body.erase(body.begin());
      Start(Body, a.next);
      Sequence& s = body.front();
      s.weight = old.weight;
      s.target = old.fade != 0.0f ? old.target : old.weight;
      s.fade = old.fade;
    } else {
      Start(Body, a.next);
    }
  }
  Blend();
}

// cAnimModel::blend
void Animator::Blend() {
  const std::vector<Bone>& bones = moves_.skeleton.bones;
  bones_.resize(bones.size());
  for (size_t i = 0; i < bones.size(); ++i) bones_[i] = bones[i].rest;
  const Skeleton& skeleton = moves_.skeleton;
  shapes_.assign(skeleton.shapeCount, 0.0f);
  constexpr float kLeast = 0.03f;
  std::vector<float> taken(bones.size(), 0.0f), pending(bones.size() + skeleton.shapes.size(), 0.0f);
  std::array<float, kMostChannels> channels{};
  for (size_t layer = 0; layer < kLayers; ++layer) {
    if (layer == Hair) {  // what hangs loose gets what the body leaves of each bone
      for (size_t i = 0; i < bones.size(); ++i) {
        taken[i] = std::min(pending[i], 1.0f);
        pending[i] = 0.0f;
      }
    }
    for (const Sequence& s : layers_[layer]) {
      for (const Track& t : s.tracks) {
        const float weight = s.weight * t.weight;
        if (!t.on || weight < kLeast) continue;
        for (size_t part = 0; part < moves_.clips.Parts(t.clip); ++part) {
          const u8 id = moves_.clips.PartId(t.clip, part);
          bool sampled = false;
          size_t count = 0;
          for (size_t i = 0; i < skeleton.shapes.size() && layer == Body; ++i) {
            const ShapePart& shapes = skeleton.shapes[i];
            if (shapes.part != id) continue;
            count = moves_.clips.Sample(t.clip, part, t.time, channels);
            sampled = true;
            float& waiting = pending[bones.size() + i];
            waiting += weight;
            float share = weight / waiting;
            if (share < kLeast) continue;
            if (share >= 1.0f - kLeast) share = 1.0f;
            for (size_t k = 0; k < shapes.mirror.size(); ++k) {
              const size_t channel = s.mirrored ? shapes.mirror[k] : k;
              float& now = shapes_[shapes.first + k];
              now += ((channel < count ? channels[channel] : 0.0f) - now) * share;
            }
          }
          for (size_t i = 0; i < bones.size(); ++i) {
            if (bones[i].part != id) continue;
            if (!sampled) count = moves_.clips.Sample(t.clip, part, t.time, channels);
            sampled = true;
            pending[i] += weight;
            float share = (1.0f - taken[i]) * weight / pending[i];
            if (share < kLeast) continue;
            if (share >= 1.0f - kLeast) share = 1.0f;
            const Pose to = FromChannels(bones[i], std::span(channels).first(count), s.mirrored, s.offset);
            bones_[i] = share == 1.0f ? to : Pose{ssx3::Blend(bones_[i].turn, to.turn, share), bones_[i].place + (to.place - bones_[i].place) * share};
          }
        }
      }
    }
  }
  for (Pose& bone : bones_) bone.place = bone.place * moves_.size;
}

// --- What a rider brings ---

RiderMoves::RiderMoves(Clips clipsIn, Skeleton skeletonIn, float sizeIn, bool goofyIn, int whoIn)
    : clips(std::move(clipsIn)), skeleton(std::move(skeletonIn)), size(sizeIn), goofy(goofyIn), who(whoIn) {
  const auto find = [&](const char* name) {
    const i32 clip = clips.Find(name);
    if (clip < 0) log::Warn("SSX 3 has no animation {}", name);
    return clip;
  };
  for (size_t i = 0; i < clipsOf.size(); ++i) clipsOf[i] = {find(kNames[i])};
  clipsOf[static_cast<size_t>(Anim::LandMedium)] = {find("L_MEDIUM"), find("L_NORMAL"), find("L_MEDIUM_2")};
  cruise = {find("RNORM_TURN_HS_2_CYC"), find("RNORM_TURN_HS_1_CYC"), find("RNORM_FWD_CYC"), find("RNORM_TURN_TS_1_CYC"), find("RNORM_TURN_TS_2_CYC")};
  crouch = {find("RCROUCH_TURN_HS_2_CYC"), find("RCROUCH_TURN_HS_1_CYC"), find("RCROUCH_FWD_CYC"), find("RCROUCH_TURN_TS_1_CYC"), find("RCROUCH_TURN_TS_2_CYC")};
  fast = {find("RFAST_TURN_HS_2_CYC"), find("RFAST_TURN_HS_1_CYC"), find("RFAST_FWD_CYC"), find("RFAST_TURN_TS_1_CYC"), find("RFAST_TURN_TS_2_CYC")};
  ice = {find("RICE_HS_2_CYC"), find("RICE_HS_1_CYC"), find("RICE_FWD_CYC"), find("RICE_TS_1_CYC"), find("RICE_TS_2_CYC")};
  crouchIce = ice;
  crouchIce[2] = find("RICECROUCH_FWD_CYC");
  crouchSlow = {find("RCROUCHSLOW_TURN_HS_CYC"), find("RCROUCHSLOW_FWD_CYC"), find("RCROUCHSLOW_TURN_TS_CYC")};
  air = {find("RAIR_HS_CYC"), find("RAIR_NORM_CYC"), find("RAIR_TS_CYC")};
  airCrouch = {air[0], find("RAIR_CROUCH_CYC"), air[2]};
  brake = {find("R_BRAKE_HS2_CYC"), find("R_BRAKE_FWD_CYC"), find("R_BRAKE_TS2_CYC")};
  rail = {{{find("RS_BAL_R_CYC"), find("RS_FWD_CYC"), find("RS_BAL_L_CYC")},
           {find("RSFS_BAL_R_CYC"), find("RSFS_FWD_CYC"), find("RSFS_BAL_L_CYC")},
           {find("RSBS_BAL_R_CYC"), find("RSBS_FWD_CYC"), find("RSBS_BAL_L_CYC")}}};
  adjust = {find("AADJ_ROT_L_CYC"), find("AADJ_ROT_BWDL_CYC"), find("AADJ_ROT_BWD_CYC"), find("AADJ_ROT_BWDR_CYC"),
            find("AADJ_ROT_FWDL_CYC"), find("AADJ_ROT_FWD_CYC"), find("AADJ_ROT_FWDR_CYC"), find("AADJ_ROT_R_CYC")};
  airLater = find("A_CYC_2");

  const auto bone = [&](const char* name) { return skeleton.Find(kBodyPart, name); };
  hips = bone("hips"), head = bone("head");
  board = skeleton.Find(kBoardPart, "board_rootg"), boardMiddle = skeleton.Find(kBoardPart, "board_childg");
  legs[0] = {bone("thighright"), bone("shinright"), bone("footright"), {}};
  legs[1] = {bone("thighleft"), bone("shinleft"), bone("footleft"), {}};
  balls = {bone("lowerspine"), head, bone("bicepleft"), bone("forearmleft"), bone("bicepright"), bone("forearmright"),
           legs[1].thigh, legs[1].shin, legs[0].thigh, legs[0].shin};
  const auto hangs = [&](i32 from, u8 first, u8 last) {
    Loose l{.bone = from};
    for (u8 part = first; part <= last && from >= 0; ++part) l.worn = l.worn || skeleton.Has(part);
    return l;
  };
  loose = {hangs(head, 15, 29), hangs(bone("middlespine"), 30, 34), hangs(hips, 36, 42)};

  // Standing as the rider does when nothing happens: how the feet are on the board, and which way the rest faces.
  Animator still(*this);
  std::vector<Pose> placed;
  for (const bool fakie : {false, true}) {
    still.Reset(fakie);
    still.Play(Anim::Cruise);
    still.Step(0.0f, {});
    Place(still.Bones(), {}, {}, placed);
    for (Loose& l : loose) {
      if (l.bone >= 0) (fakie ? l.fakie : l.usual) = placed[static_cast<size_t>(l.bone)].turn.Inverse();
    }
    if (fakie || boardMiddle < 0) continue;
    const Pose back = placed[static_cast<size_t>(boardMiddle)].Inverse();
    for (Leg& leg : legs) {
      if (leg.foot >= 0) leg.onBoard = back * placed[static_cast<size_t>(leg.foot)];
    }
  }
}

void RiderMoves::Place(const std::vector<Pose>& bones, const Pose& riderAt, const Pose& boardAt, std::vector<Pose>& out) const {
  out.resize(skeleton.bones.size());
  for (size_t i = 0; i < out.size(); ++i) {
    const Bone& bone = skeleton.bones[i];
    const Pose& from = bone.parent >= 0 ? out[static_cast<size_t>(bone.parent)] : bone.part == kBoardPart ? boardAt : riderAt;
    const Pose placed = from * (i < bones.size() ? bones[i] : bone.rest);
    out[i] = {placed.turn.Unit(), placed.place};
  }
}

void RiderMoves::StandOnBoard(float part, std::vector<Pose>& placed) const {
  if (part <= 0.0f || boardMiddle < 0) return;
  for (const Leg& leg : legs) {
    if (leg.thigh < 0 || leg.shin < 0 || leg.foot < 0) continue;
    const Pose target = placed[static_cast<size_t>(boardMiddle)] * leg.onBoard;
    Pose &foot = placed[static_cast<size_t>(leg.foot)], &shin = placed[static_cast<size_t>(leg.shin)], &thigh = placed[static_cast<size_t>(leg.thigh)];
    foot = {Blend(foot.turn, target.turn, part), foot.place + (target.place - foot.place) * part};
    const float upper = skeleton.bones[static_cast<size_t>(leg.shin)].rest.place.x * size, lower = skeleton.bones[static_cast<size_t>(leg.foot)].rest.place.x * size;
    if (!(upper > 0.0f) || !(lower > 0.0f)) continue;
    const Vec3 toFoot = foot.place - thigh.place;
    const float bend = (Dot(toFoot, toFoot) - upper * upper - lower * lower) * 0.5f / (upper * lower);
    const Pose knee{Quat::About({0, 0, 1}, std::asin(std::clamp(bend, -1.0f, 1.0f)) - kPi * 0.5f), {upper, 0, 0}};
    const Vec3 reach = (thigh * knee).Point({lower, 0, 0}) - thigh.place;
    const Vec3 axis = Cross(Normalised(reach), Normalised(toFoot));
    if (const float sine = Length(axis); sine > 1e-5f) thigh.turn = Quat::About(axis * (1.0f / sine), std::asin(std::min(sine, 1.0f))) * thigh.turn;
    shin = thigh * knee;
  }
}

}  // namespace ssx::online::ssx3
