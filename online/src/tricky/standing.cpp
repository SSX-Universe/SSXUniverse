#include "standing.h"

#include "riders.h"

#include "ai/boarderanim.h"
#include "bx/core/hashname.h"
#include "rider_model.h"
#include "ssx/online/bytes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iterator>
#include <utility>

namespace ssx::online::tricky {
namespace {

using online::Placement;
using online::Vec3;

constexpr size_t kRecord = sizeof(game::tSequenceFrames), kFileHeader = sizeof(game::tAnimFileHeader);
static_assert(kRecord == 0x24 && kFileHeader == 12 && sizeof(game::tAnimJoint) == RiderJoints::kJointBytes);

// The animations of a rider in the game's menus, by their numbers there (cBoarderAnim::getAnimKey).
constexpr const char* kRiderLetters[] = {"ED", "KA", "LU", "MA", "MO", "ZO", "JP", "EL", "PS", "SE", "BR", "MR"};
constexpr const char* kClips[] = {"FEINIT", "FE_TRANS1", "FE_TRANS2", "FE_TRANS3", "FE_TRANS4", "FE_CYCLE"};

// Whether a track (tAnimTrack::getValue) stays inside the file at every one of `frames` frames.
bool TrackFits(const online::Bytes& d, size_t at, int frames) {
  const auto size = [&](size_t from, int count) -> size_t {  // of a piece; 0 for none
    constexpr size_t kNumber = 3;
    switch (d.U16(from) & 15) {
      case 0: return 2 + kNumber;
      case 1: return 2 + kNumber * 2;
      case 2: return 2 + kNumber * 3;
      case 3: return 2 + kNumber * 4;
      case 4: return 2 + static_cast<size_t>(count) * 4;
      case 6: return 2 + kNumber * 2 + static_cast<size_t>(count);
      case 7: return 2 + kNumber * 2 + static_cast<size_t>(count) * 2;
      default: return 0;
    }
  };
  if (!d.Has(at, 2)) return false;
  if ((d.U16(at) & 15) != 5) {
    const size_t whole = size(at, frames);
    return whole > 0 && d.Has(at, whole);
  }
  const int pieces = d.U16(at) >> 4;
  if (pieces < 1 || pieces > 127) return false;  // the game counts them in a signed byte
  at += 2;
  for (int i = 0; i < pieces; ++i) {
    if (!d.Has(at, 2)) return false;
    const int count = d.I16(at) >> 4;
    const size_t whole = count > 0 ? size(at, count) : 0;
    if (whole == 0 || !d.Has(at, whole)) return false;
    at += whole;
  }
  return true;
}

class FrontEndRider final : public online::Standing {
public:
  FrontEndRider(std::shared_ptr<const RiderJoints> rider, float size, std::vector<u8> clips) : rider_(std::move(rider)), size_(size), clips_(std::move(clips)) {
    banks_.Entry.setData(reinterpret_cast<char*>(clips_.data()));
    for (const RiderJoints::Part& part : rider_->parts) {
      std::vector<game::tAnimJoint>& joints = joints_.emplace_back(part.joints.size());
      for (size_t i = 0; i < joints.size(); ++i) std::memcpy(&joints[i], part.joints[i].data(), sizeof(game::tAnimJoint));
    }
    for (size_t i = 0; i < joints_.size(); ++i) {
      const RiderJoints::Part& part = rider_->parts[i];
      if (joints_[i].empty() && part.shapes == 0) continue;
      game::cBoarderSkeleton& skeleton = skeletons_.emplace_back();
      skeleton.PartId = part.id;
      skeleton.Joints = joints_[i].empty() ? nullptr : joints_[i].data();
      skeleton.NumJoints = static_cast<int>(joints_[i].empty() ? part.shapes : joints_[i].size());
      skeleton.FirstMaskBit = static_cast<int>(part.firstBone);
      partOf_.push_back(i);
    }
    state_.bones.resize(rider_->bones);
    state_.shapes.resize(rider_->shapes);
    anim_ = std::make_unique<game::cBoarderAnim>(skeletons_.data(), static_cast<int>(skeletons_.size()), rider_->rider, &banks_);
    // The animations are from the middle of the game's place for them, where they and their board are side by side.
    Play(game::kAID_FE_CYCLE, 0.0f);
    if (!skeletons_.empty()) at_ = Vec3{skeletons_[0].JointPositions[0].Vector.X, skeletons_[0].JointPositions[0].Vector.Y, 0.0f} * 0.01f;
    // Whoever is chosen does something of theirs first, then stands there (cFE3DCharacter::update).
    Play(game::kAID_FE_TRANS1 + rider_->rider % 4, 0.0f);
    Show({});
  }

  void Follow(const online::Standing& before) override {
    const auto& b = static_cast<const FrontEndRider&>(before);  // the same character is the same game's
    due_ = b.due_, toBoard_ = b.toBoard_, waits_ = b.waits_;
    Play(b.playing_, b.time_);
  }

  void Step(const Look& look, float seconds) override {
    constexpr float kStep = 1.0f / 60.0f;
    constexpr int kMostAtOnce = 10;
    if (look.waits && !waits_) {
      waits_ = true;
      Play(look.staged ? game::kAID_FEINIT : game::kAID_FE_CYCLE, 0.0f);  // as whoever isn't chosen there passes the time
    }
    due_ = std::min(due_ + seconds, kStep * kMostAtOnce);
    for (; due_ >= kStep; due_ -= kStep) {
      if (playing_ != game::kAID_FE_CYCLE && playing_ != game::kAID_FEINIT && anim_->isCurrentAnimEndFlag(game::kSEQR_Body)) Play(game::kAID_FE_CYCLE, 0.0f);
      anim_->updateAnimation(1.0f);
      anim_->expireAnimation();
      time_ += 0.5f;  // of the animations' 30 frames a second
      const float to = ListsBoards(look.list) ? 1.0f : 0.0f;
      toBoard_ += std::clamp(to - toBoard_, -kStep * 2.0f, kStep * 2.0f);
    }
    Show(look);
  }
  const std::vector<Image>& Pictures() const override { return none_; }
  const State& Now() const override { return state_; }

private:
  void Play(int id, float from) {
    playing_ = id;
    time_ = from;
    int frames = 0;
    for (const RiderJoints::Clip& c : rider_->clips) frames = c.id == id ? c.frames : frames;
    anim_->play(id, frames > 1 ? static_cast<int>(id == game::kAID_FE_CYCLE ? std::fmod(from, static_cast<float>(frames - 1)) : std::min(from, static_cast<float>(frames - 1))) : 0);
    anim_->updateAnimation(0.0f);
  }

  // cFE3DCharacter::render, with a camera of our own: the game's goes around twelve of them.
  void Show(const Look& look) {
    // The animations have them face along x, on a floor at 0. Here they face whoever dresses them, a little aside, and while
    // boards are chosen turn until theirs does, which floats beside them.
    const float turn = look.turn + (look.waits ? 0.0f : std::lerp(-1.25f, -0.1f, toBoard_)), s = std::sin(turn) * size_, c = std::cos(turn) * size_;
    Placement stands{{c, s, 0.0f}, {-s, c, 0.0f}, {0.0f, 0.0f, size_}, {}};
    stands.offset = stands.Point(at_) * -1.0f;
    if (look.staged) {  // as the animations have them and their board, turned about themselves by the player
      const float ts = std::sin(look.turn) * size_, tc = std::cos(look.turn) * size_;
      stands.x = {tc, ts, 0.0f}, stands.y = {-ts, tc, 0.0f};
      stands.offset = at_ * size_ - stands.Direction(at_);
    }
    for (size_t k = 0; k < skeletons_.size(); ++k) {
      const RiderJoints::Part& part = rider_->parts[partOf_[k]];
      const game::cBoarderSkeleton& skeleton = skeletons_[k];
      for (size_t i = 0; i < part.shapes && !skeleton.Joints; ++i) state_.shapes[part.firstShape + i] = std::clamp(skeleton.MorphWeights[i], -2.0f, 2.0f);
      for (size_t i = 0; skeleton.Joints && i < part.joints.size(); ++i) {
        const auto& angles = skeleton.JointAngles[i].Vector;
        const auto& at = skeleton.JointPositions[i].Vector;
        const i32 parent = part.parents[i];
        state_.bones[part.firstBone + i] = online::Combine(JointPlace({at.X, at.Y, at.Z}, {angles.X, angles.Y, angles.Z}), parent >= 0 ? state_.bones[static_cast<size_t>(parent)] : stands);
      }
    }
    if (look.waits) state_.bones[rider_->board].offset = {0.0f, 100.0f, 0.0f};  // as the game puts it away (ShowBoard)
    state_.head = state_.bones[rider_->head].offset;

    state_.light = MenuLight(!look.waits, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f});  // as the camera below looks

    // They stand to the right of the menu, closer from their feet to their head as the player asks for it. While boards are
    // chosen it is theirs that is looked at.
    constexpr float kHalfView = 0.36f;  // of the picture's height, as an angle's tangent
    const float tall = 2.0f * size_, near = 0.85f;
    const Vec3 board = state_.bones[rider_->board].offset;
    const float away = std::lerp(std::lerp(tall * 0.62f / kHalfView, near / kHalfView, look.closer), 1.25f / kHalfView, toBoard_);
    const float height = std::lerp(std::lerp(tall * 0.5f, std::lerp(0.45f, tall * 0.85f, look.up * 0.5f + 0.5f), look.closer), board.z, toBoard_);
    const float across = std::lerp(0.0f, board.x, toBoard_) - away * kHalfView * 0.62f;
    state_.camera = {.position = {across, -away, height}, .yaw = 1.5707963f, .pitch = 0.0f, .fieldOfView = 2.0f * std::atan(kHalfView)};
  }

  std::shared_ptr<const RiderJoints> rider_;
  float size_;
  std::vector<u8> clips_;
  game::cAnimBankMan banks_;
  std::vector<std::vector<game::tAnimJoint>> joints_;  // by part
  std::vector<game::cBoarderSkeleton> skeletons_;
  std::vector<size_t> partOf_;  // whose skeleton each is
  std::unique_ptr<game::cBoarderAnim> anim_;
  int playing_ = game::kAID_FE_CYCLE;
  float time_ = 0.0f, due_ = 0.0f, toBoard_ = 0.0f;
  Vec3 at_;  // m, where they stand in the animations
  bool waits_ = false;
  std::vector<Image> none_;
  State state_;
};

}  // namespace

// getPlainLights and getBrightLights (fe/fe3dcharacter.cpp).
LightAround MenuLight(bool bright, Vec3 right, Vec3 up, Vec3 ahead) {
  struct Lamp {
    Vec3 colour;
    float pitch, yaw;  // degrees
  };
  constexpr std::array<Lamp, 3> kPlain{{{{1.25f, 1.25f, 1.25f}, 60, 0}, {{1.25f, 1.25f, 1.25f}, 120, 0}, {}}};
  constexpr std::array<Lamp, 3> kBright{{{{10, 10, 10}, 75, 58}, {{2.1f, 1.9f, 1.7f}, 345, 20}, {{1, 1, 2}, 285, -20}}};
  constexpr float kFull = online::kLightOne / 255.0f, kDegree = 0.017453292f;  // 1 is a picture as it is, which this engine has at twice that
  const std::array<Lamp, 3>& lamps = bright ? kBright : kPlain;
  LightAround light;
  light.terms.fill({});
  light.terms[0] = Vec3{1, 1, 1} * ((bright ? 0.1f : 0.25f) * kFull);
  for (size_t i = 0; i < lamps.size(); ++i) {
    const float p = lamps[i].pitch * kDegree, y = lamps[i].yaw * kDegree;
    light.beams[i] = {right * (std::cos(p) * std::cos(y)) + up * std::sin(y) + ahead * (std::sin(p) * std::cos(y)), lamps[i].colour * kFull};
  }
  return light;
}

namespace {

// `names`: null for all there are.
bool Check(std::span<const u8> clips, const std::vector<RiderJoints::Part>& parts, const std::span<const std::string>* names, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  const online::Bytes d(clips);
  const i32 count = d.I16(2);
  const size_t offsets = d.U32(4), data = d.U32(8);
  if (!d.Has(0, kFileHeader) || count <= 0 || !d.Has(kFileHeader, static_cast<size_t>(count) * kRecord) || offsets % 4 != 0 || !d.Has(offsets, 0) || !d.Has(data, 0)) return fail("the animations are damaged");
  std::vector<i32> wanted;
  if (names) {
    for (const std::string& name : *names) {
      const i32 hash = static_cast<i32>(game::bxStringHash(name.c_str()));
      i32 clip = 0;
      while (clip < count && d.I32(kFileHeader + static_cast<size_t>(clip) * kRecord) != hash) ++clip;
      if (clip == count) return fail("an animation is missing");
      wanted.push_back(clip);
    }
  } else {
    for (i32 clip = 0; clip < count; clip += 1 + d.U8(kFileHeader + static_cast<size_t>(clip) * kRecord + 9)) wanted.push_back(clip);
  }
  for (const i32 clip : wanted) {
    const size_t record = kFileHeader + static_cast<size_t>(clip) * kRecord;
    const i32 frames = d.U16(record + 10), children = d.U8(record + 9);
    if (frames < 1 || children < 1 || children > 8 || clip + children >= count) return fail("an animation is damaged");
    for (i32 i = 1; i <= children; ++i) {
      const size_t child = record + static_cast<size_t>(i) * kRecord;
      if (d.U8(child + 9) != 0) return fail("an animation has more in it than it should");
      const auto part = std::find_if(parts.begin(), parts.end(), [&](const RiderJoints::Part& p) { return p.id == d.U8(child + 8); });
      if (part == parts.end()) continue;  // nothing plays it
      size_t tracks = part->joints.empty() ? part->shapes : 0;
      for (const auto& joint : part->joints) {
        u16 flags;
        std::memcpy(&flags, joint.data() + 0x14, sizeof(flags));
        tracks += ((flags & game::kJoint_PositionTracks) ? 3u : 0u) + ((flags & game::kJoint_AngleTracks) ? 3u : 0u);
      }
      const size_t first = offsets + size_t{d.U32(child + 4)} * 4;
      if (tracks > std::size(game::tSequenceAnim{}.Tracks) || !d.Has(first, tracks * 4)) return fail("an animation has too few tracks");
      for (size_t t = 0; t < tracks; ++t) {
        if (!TrackFits(d, data + size_t{d.U32(first + t * 4)}, frames)) return fail("a track of an animation is damaged");
      }
    }
  }
  return true;
}

}  // namespace

bool CheckClips(std::span<const u8> clips, const std::vector<RiderJoints::Part>& parts, std::span<const std::string> names, std::string* error) { return Check(clips, parts, &names, error); }
bool CheckBank(std::span<const u8> bank, const std::vector<RiderJoints::Part>& parts, std::string* error) { return Check(bank, parts, nullptr, error); }

std::unique_ptr<online::Standing> MakeStanding(const online::Character& character, std::vector<u8> clips, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return nullptr;
  };
  if (!character.moves || std::string_view(character.moves->GameId()) != "tricky") return fail("they aren't one of SSX Tricky's riders");
  auto rider = std::make_shared<RiderJoints>(static_cast<const RiderJoints&>(*character.moves));
  if (rider->rider < 0 || static_cast<size_t>(rider->rider) >= std::size(kRiderLetters)) return fail("SSX Tricky has no such rider");
  std::vector<std::string> names;
  for (const char* clip : kClips) names.push_back(std::string("fe") + kRiderLetters[rider->rider] + clip);
  clips.resize((clips.size() + 3) & ~size_t{3});
  if (!CheckClips(clips, rider->parts, names, error)) return nullptr;
  const online::Bytes d(clips);
  for (size_t i = 0; i < names.size(); ++i) {
    size_t record = kFileHeader;
    while (d.I32(record) != static_cast<i32>(game::bxStringHash(names[i].c_str()))) record += kRecord;
    rider->clips.push_back({static_cast<int>(i), static_cast<int>(d.U16(record + 10))});
  }
  return std::make_unique<FrontEndRider>(std::move(rider), character.anatomy.size, std::move(clips));
}

}  // namespace ssx::online::tricky
