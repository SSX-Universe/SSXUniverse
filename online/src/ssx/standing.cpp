#include "standing.h"

#include "ai/boarderanim.h"
#include "animation/animbank.h"
#include "riders.h"
#include "ssx/online/bytes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string_view>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

using online::Placement;
using online::Vec3;

constexpr float kPi = 3.1415927f;
constexpr size_t kRecord = sizeof(game::tSequenceFrames), kFileHeader = sizeof(game::tAnimFileHeader);
static_assert(kRecord == 0x2C && kFileHeader == 16 && std::size(game::kPlayerClipCodes) == 513);
constexpr size_t kMostParts = 17, kMostJoints = 22, kMostChildren = 8;  // cBoarderModel::Poses, tBlendedPose, tSequenceAnim

// Each rider's animations for when they are chosen, and what they pass the time with, by the clips' numbers (kPlayerClipCodes):
// gRiderSequenceInfo's for the states of the character's screen.
struct MenuClips {
  std::array<int, 3> does, sways;
};
constexpr std::array<MenuClips, 8> kMenuClips{{{{385, 387, 389}, {386, 388, 390}},    // Hiro
                                               {{431, 432, 433}, {434, 434, 434}},    // Kaori
                                               {{417, 418, 419}, {420, 420, 420}},    // Jurgen
                                               {{449, 448, 447}, {450, 450, 450}},    // Mac
                                               {{462, 461, 463}, {465, 464, 466}},    // Moby
                                               {{478, 479, 477}, {481, 482, 480}},    // Zoe
                                               {{401, 402, 403}, {404, 405, 406}},    // JP
                                               {{369, 370, 371}, {372, 373, 374}}}};  // Elise

// Those whom nobody can be in the game are never seen in its menus. They do there what one of the eight does who is built like
// them (by gRiderRecords' place, from the ninth on).
constexpr std::array<u8, 16> kStandsLike{3, 0, 6, 3, 6, 4, 3, 2, 4, 2, 1, 5, 5, 7, 5, 7};

bool HasClips(int rider) { return StandsLike(rider) >= 0; }
const MenuClips& ClipsOf(int rider) { return kMenuClips[static_cast<size_t>(StandsLike(rider))]; }

game::tClipCode CodeOf(int clip, BoardKind kind) { return {game::kPlayerClipCodes[clip][kind]}; }

class FrontEndRider final : public online::Standing {
public:
  FrontEndRider(std::shared_ptr<const RiderParts> rider, std::vector<u8> clips, const RiderPreview& preview)
      : rider_(std::move(rider)), clips_(std::move(clips)), preview_(preview), sequence_(&banks_, rider_->kind) {
    const int bank = CodeOf(ClipsOf(rider_->rider).does[0], rider_->kind).bank();
    banks_.Entries[bank].setFile(reinterpret_cast<game::tAnimFileHeader*>(clips_.data()));
    for (const RiderParts::Part& part : rider_->parts) poses_[part.id] = &pose_[part.id];
    state_.bones.resize(rider_->bones);
    // The animations are about the middle of the game's place for them; they are put with their feet there.
    Play(false, 0.0f);
    at_ = Middle();
    Play(true, 0.0f);  // whoever is chosen does something of theirs first
    Show({});
  }

  std::shared_ptr<const online::Figure> Finer() const override { return rider_->finer; }

  void Follow(const online::Standing& before) override {
    const auto& b = static_cast<const FrontEndRider&>(before);  // the same character is the same game's
    due_ = b.due_, toBoard_ = b.toBoard_, waits_ = b.waits_, boardTurn_ = b.boardTurn_, which_ = b.which_;
    riderPlace_ = b.riderPlace_, boardPlace_ = b.boardPlace_, boardAngle_ = b.boardAngle_, riderTurn_ = b.riderTurn_, lastTurn_ = b.lastTurn_;
    Play(b.does_, b.sequence_.Frames[0]);
  }

  void Step(const Look& look, float seconds) override {
    constexpr float kStep = 1.0f / 60.0f;
    constexpr int kMostAtOnce = 10;
    if (look.waits && !waits_) waits_ = true, Play(false, 0.0f);
    due_ = std::min(due_ + seconds, kStep * kMostAtOnce);
    for (; due_ >= kStep; due_ -= kStep) {
      if (does_ && sequence_.HasExpired) {
        which_ = (which_ + 1) % 3;
        Play(false, 0.0f);
      }
      game::advanceClipState(&sequence_, 1.0f);
      const float to = look.list == kBoardList ? 1.0f : 0.0f;
      toBoard_ += std::clamp(to - toBoard_, -kStep * 2.0f, kStep * 2.0f);
      if (to > 0.0f) boardTurn_ = std::fmod(boardTurn_ + kStep, 6.2831855f);  // slowly around, to be seen from both sides
      // cFE3DBoardObject::draw: what is chosen comes nearer, and a board keeps turning.
      riderPlace_ = riderPlace_ + (Vec3{-100.0f, look.list == kSuitList ? 200.0f : 250.0f, -100.0f} - riderPlace_) * (1.0f / 20.0f);
      boardPlace_ = boardPlace_ + (Vec3{-30.0f, to > 0.0f ? 200.0f : 250.0f, -100.0f} - boardPlace_) * (1.0f / 20.0f);
      // The player turns what is chosen.
      const float turned = std::remainder(look.turn - lastTurn_, 2.0f * kPi);
      lastTurn_ = look.turn;
      (to > 0.0f ? boardAngle_ : riderTurn_) += turned;
      if (to > 0.0f) boardAngle_ += kPi / 60.0f;
      else boardAngle_ += std::remainder(kPi - boardAngle_, 2.0f * kPi) / 10.0f;
      boardAngle_ = std::remainder(boardAngle_, 2.0f * kPi);
    }
    game::setupAnimation(&sequence_, poses_);
    Show(look);
  }
  const std::vector<Image>& Pictures() const override { return none_; }
  const State& Now() const override { return state_; }

private:
  void Play(bool does, float from) {
    does_ = does;
    const MenuClips& clips = ClipsOf(rider_->rider);
    sequence_.reset();
    sequence_.Count = 1;
    game::setStateClip(&sequence_, 0, does ? clips.does[static_cast<size_t>(which_)] : clips.sways[static_cast<size_t>(which_)]);
    sequence_.IsLooping = !does;
    sequence_.Frames[0] = std::clamp(from, 0.0f, static_cast<float>(static_cast<int>(sequence_.Anims[0]->Frames->Count) - 1));
    game::setupAnimation(&sequence_, poses_);
  }

  Vec3 Middle() const {
    const auto& p = pose_[kPartBody].Position.Vector;
    return Vec3{p.X, p.Y, 0.0f} * (0.01f * rider_->size);
  }

  // cFE3DBoardObject::draw, with a camera of our own: the game's looks past its own menu.
  void Show(const Look& look) {
    // The animations have them face along x (as in SSX Tricky's). Here they face whoever dresses them.
    const float turn = look.staged ? riderTurn_ - 0.5f * kPi : look.turn + (look.waits ? 0.0f : std::lerp(-1.25f, -0.35f, toBoard_)), s = std::sin(turn), c = std::cos(turn), size = rider_->size;
    Placement stands{{c * size, s * size, 0.0f}, {-s * size, c * size, 0.0f}, {0.0f, 0.0f, size}, {}};
    stands.offset = look.staged ? riderPlace_ * 0.01f : stands.Direction(at_) * (-1.0f / size);
    for (const RiderParts::Part& part : rider_->parts) {
      const game::tBlendedPose& pose = pose_[part.id];
      for (size_t i = 0; i < part.at.size(); ++i) {
        constexpr float kAngle = 6.2831855f / 16384.0f;  // a full turn is 0x4000
        const game::tJointAngles a = i < kMostJoints ? pose.Joints[i] : game::tJointAngles{};
        Vec3 at = part.at[i];
        if (part.placed && pose.HasExtras) at = {pose.Extras[i].Vector.X, pose.Extras[i].Vector.Y, pose.Extras[i].Vector.Z};
        if (part.id == kPartBody && i == 0) at = {pose.Position.Vector.X, pose.Position.Vector.Y, pose.Position.Vector.Z};
        const i32 parent = part.parents[i];
        state_.bones[part.firstBone + i] =
            online::Combine(BonePlace(at, {static_cast<float>(a.X) * kAngle, static_cast<float>(a.Y) * kAngle, static_cast<float>(a.Z) * kAngle}), parent >= 0 ? state_.bones[static_cast<size_t>(parent)] : stands);
      }
    }
    state_.head = state_.bones[rider_->head].offset;

    // The board floats beside them, upright (BoardPlace, BoardAngle).
    const float small = rider_->kind == kBoardAlpine ? size * 0.8f : size;  // kLoad_SmallAlpineBoard
    const float t = look.staged ? boardAngle_ - 0.5f * kPi : kPi + boardTurn_, bs = std::sin(t) * small, bc = std::cos(t) * small;
    state_.bones[rider_->board] = {{0.0f, 0.0f, small}, {-bc, -bs, 0.0f}, {bs, -bc, 0.0f}, look.waits ? Vec3{0.0f, 100.0f, 0.0f} : look.staged ? (boardPlace_ + Vec3{preview_.boardX, 0.0f, preview_.boardZ}) * 0.01f : Vec3{0.95f * size, 0.0f, 1.0f * size}};

    // drawRider's light: half of it from everywhere, and one lamp behind the camera to its left.
    state_.light.terms.fill({});
    state_.light.beams = {};
    constexpr float kFull = online::kLightOne / 255.0f;
    state_.light.terms[0] = Vec3{1, 1, 1} * (0.4f * kFull);
    state_.light.beams[0] = {{0.70710677f, -0.70710677f, 0.0f}, Vec3{1, 1, 1} * kFull};

    if (look.staged) {
      // The game's own (lessonManSetViewportPerspective, setViewFromAngles), whose angle is half of what a 4:3 picture shows
      // from side to side. It goes towards them as far as the player likes, from their feet to their head.
      constexpr float kNearest = 0.6f;  // of the way
      const Vec3 eye{-1.0f, -3.4f, 0.288f}, to = stands.offset + Vec3{0.0f, 0.0f, 0.288f + 0.75f * look.up * size};
      state_.camera = {.position = eye + (to - eye) * (look.closer * kNearest), .yaw = 0.5f * kPi - preview_.yaw, .pitch = -preview_.pitch, .fieldOfView = 2.0f * std::atan(std::tan(0.3926991f) * 0.75f)};
      return;
    }

    // They stand to the right of the menu, closer from their feet to their head as the player asks for it.
    constexpr float kHalfView = 0.36f;  // of the picture's height, as an angle's tangent
    const float tall = 2.0f * size, near = 0.85f;
    const Vec3 board = {0.95f * size, 0.0f, 1.0f * size};
    const float away = std::lerp(std::lerp(tall * 0.62f / kHalfView, near / kHalfView, look.closer), 1.1f * size / kHalfView, toBoard_);
    const float height = std::lerp(std::lerp(tall * 0.5f, std::lerp(0.45f, tall * 0.85f, look.up * 0.5f + 0.5f), look.closer), board.z, toBoard_);
    const float across = std::lerp(0.0f, board.x, toBoard_) - away * kHalfView * 0.62f;
    state_.camera = {.position = {across, -away, height}, .yaw = 1.5707963f, .pitch = 0.0f, .fieldOfView = 2.0f * std::atan(kHalfView)};
  }

  std::shared_ptr<const RiderParts> rider_;
  std::vector<u8> clips_;
  RiderPreview preview_;
  game::cAnimBankMan banks_;
  game::cBoarderSequence sequence_;
  std::array<game::tBlendedPose, kMostParts> pose_;
  game::tBlendedPose* poses_[kMostParts] = {};
  bool does_ = false, waits_ = false;
  int which_ = 0;  // of their three
  float due_ = 0.0f, toBoard_ = 0.0f, boardTurn_ = 0.0f;
  Vec3 riderPlace_{-100.0f, 250.0f, -100.0f}, boardPlace_{-30.0f, 250.0f, -100.0f};  // cm: on the game's own screen
  float boardAngle_ = kPi, riderTurn_ = 0.0f, lastTurn_ = 0.0f;
  Vec3 at_;  // m, where they stand in the animations
  std::vector<Image> none_;
  State state_;
};

}  // namespace

int StandsLike(int rider) {
  if (rider < 0) return -1;
  const size_t who = static_cast<size_t>(rider);
  return who < kMenuClips.size() ? rider : who - kMenuClips.size() < kStandsLike.size() ? kStandsLike[who - kMenuClips.size()] : -1;
}

int MenuBank(const online::Character& character) {
  if (!character.moves || std::string_view(character.moves->GameId()) != "ssx") return -1;
  const auto& rider = static_cast<const RiderParts&>(*character.moves);
  return HasClips(rider.rider) ? CodeOf(ClipsOf(rider.rider).does[0], rider.kind).bank() : -1;
}

bool CheckBank(std::span<const u8> bank, const std::vector<RiderParts::Part>& parts, std::string* error, bool hair) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  const online::Bytes d(bank);
  const size_t clips = d.U32(4), data = d.U32(8), count = d.U16(12);
  if (!d.Has(0, kFileHeader) || count == 0 || clips % 4 != 0 || data % 4 != 0 || !d.Has(clips, count * kRecord) || !d.Has(data, 0)) return fail("the animations are damaged");
  // tSequenceFrames' bits
  const auto bits = [&](size_t clip, u32 first, u32 many) { return d.U32(clips + clip * kRecord + 12) >> first & ((1u << many) - 1); };
  for (size_t clip = 0; clip < count;) {
    const u32 frames = bits(clip, 7, 8), children = bits(clip, 15, 4);
    if (frames < 1 || children < 1 || children > kMostChildren || clip + children >= count) return fail("an animation is damaged");
    bool body = false;
    for (size_t i = clip + 1; i <= clip + children; ++i) {
      const u32 joints = bits(i, 19, 5), id = bits(i, 24, 5);
      const size_t from = d.U32(clips + i * kRecord + 4), frame = d.U32(clips + i * kRecord + 8);
      if (bits(i, 15, 4) != 0 || joints > kMostJoints || id >= kMostParts || bits(i, 7, 8) < frames) return fail("an animation has more in it than it should");
      if (from % 4 != 0 || frame % 2 != 0 || frame > 4096 || frame < 12 + joints * 6 + (bits(i, 5, 1) != 0 ? joints * 12 : 0) || !d.Has(data + from, frame * bits(i, 7, 8))) return fail("an animation is cut off");
      const auto part = std::find_if(parts.begin(), parts.end(), [&](const RiderParts::Part& p) { return p.id == id; });
      if (part != parts.end() && part->at.size() > joints) return fail("an animation has too few joints");
      body = body || id == kPartBody;
    }
    if (body == hair) return fail("an animation moves nobody");
    clip += 1 + children;
  }
  return true;
}

std::unique_ptr<online::Standing> MakeStanding(const online::Character& character, std::vector<u8> clips, const RiderPreview& preview, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return nullptr;
  };
  if (MenuBank(character) < 0) return fail("they aren't one of SSX (2000)'s riders");
  auto rider = std::static_pointer_cast<const RiderParts>(character.moves);
  clips.resize((clips.size() + 3) & ~size_t{3});
  if (!CheckBank(clips, rider->parts, error)) return nullptr;
  const online::Bytes d(clips);
  const MenuClips& own = ClipsOf(rider->rider);
  for (const std::array<int, 3>& some : {own.does, own.sways}) {
    for (const int clip : some) {
      const game::tClipCode code = CodeOf(clip, rider->kind);
      if (code.bank() != MenuBank(character) || static_cast<u32>(code.clip()) >= d.U16(12) || (d.U32(d.U32(4) + static_cast<size_t>(code.clip()) * kRecord + 12) >> 15 & 15) == 0) return fail("an animation is missing");
    }
  }
  return std::make_unique<FrontEndRider>(std::move(rider), std::move(clips), preview);
}

}  // namespace ssx::online::ssx1
