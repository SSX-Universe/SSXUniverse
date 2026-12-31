#include "ssx/core/same_math.h"
#include "animations.h"

#include "bytes.h"
#include "program.h"
#include "ssx/core/log.h"

#include "common.h"
#include "outside.h"
#include "ai/rideranim.h"
#include "animation/animdatabase.h"
#include "animation/animmodel.h"
#include "animation/gameanimmap.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ssx::online::ssx3 {
namespace {

using game::tMdfBone;
static_assert(sizeof(tMdfBone) == SkeletonPart::kBoneBytes);

// ---- The animation file

void Put32(std::vector<u8>& out, size_t at, u32 value) {
  for (size_t i = 0; i < 4; ++i) out[at + i] = static_cast<u8>(value >> (i * 8));
}
void Put16(std::vector<u8>& out, size_t at, u32 value) {
  for (size_t i = 0; i < 2; ++i) out[at + i] = static_cast<u8>(value >> (i * 8));
}

constexpr size_t kHeader = 16, kClip = 20, kChunk = 8;
constexpr u32 kStillFrames = 16;
constexpr size_t kPast = 2048;  // what is between two frames is worked out from a row past the last one too

// A file with one animation that moves nothing.
std::vector<u8> StillClip() {
  std::vector<u8> out(kHeader + kClip + 4 + kPast);
  const u32 end = static_cast<u32>(kHeader + kClip);
  out[1] = 0;
  Put16(out, 2, 1);
  Put32(out, 4, end);
  Put32(out, 8, end);
  Put32(out, 12, end);
  Put16(out, kHeader + 10, 1);             // chunks for each part, of which there are none
  Put16(out, kHeader + 12, kStillFrames);
  Put16(out, kHeader + 14, kStillFrames);
  return out;
}

// Whether a chunk's values are all inside the file (dcmpInitFrameAccessor).
bool ValidChunk(const Bytes& d, size_t start, size_t frames) {
  enum : u8 { Constant = 1, Linear, Quadratic, Cubic, TwoLine, Bytes1, Bytes2, Shorts, Floats };
  constexpr std::array<u8, 10> kNumbers{0, 1, 2, 3, 4, 3, 2, 2, 2, 0};
  if (!d.Has(start, 1)) return false;
  const size_t count = d.U8(start);
  size_t at = start + 1;
  std::array<size_t, 16> columns{};
  for (size_t i = 0; i < count; ++i) {
    const u8 pair = d.U8(at + i / 2), type = static_cast<u8>(i % 2 == 0 ? pair >> 4 : pair & 15);
    if (type > Floats) return false;
    ++columns[type];
  }
  at += (count + 1) / 2;
  for (size_t type = 0; type < kNumbers.size(); ++type) at += columns[type] * (size_t{kNumbers[type]} * 3 + (type == TwoLine ? 2 : 0));
  at += frames * columns[Bytes1] + (frames / 2 + 1) * columns[Bytes2] + 1 + frames * columns[Shorts] * 2 + 3 + frames * columns[Floats] * 4;
  return at <= d.Size() + 4;  // with what may be left out between them
}

// Takes out what can't be played. False if nothing is left to look for.
bool MendClips(std::vector<u8>& data) {
  const Bytes d(data);
  const size_t count = d.U16(2), chunksAt = d.U32(4), marksAt = d.U32(8), channelsAt = d.U32(12);
  if (!d.Has(kHeader, count * kClip) || chunksAt > d.Size() || marksAt > d.Size() || channelsAt > d.Size()) return false;
  size_t bad = 0;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = kHeader + i * kClip;
    const size_t first = d.U32(at + 4), parts = d.U16(at + 8), chunks = d.U16(at + 10), frames = d.U16(at + 12), each = d.U16(at + 14);
    bool good = frames >= 2 && each >= 2 && chunks >= 1 && first < d.Size() && d.Has(chunksAt + first * kChunk, parts * chunks * kChunk) &&
                (frames - 2) / (each - 1) < chunks;
    for (size_t k = 0; good && k < parts * chunks; ++k) {
      const size_t chunk = chunksAt + (first + k) * kChunk, in = k % chunks;
      const size_t start = channelsAt + d.U32(chunk), has = d.U16(chunk + 6), before = in * (each - 1);
      const size_t needs = frames > before ? std::min(in + 1 == chunks ? frames : each, frames - before) : 1;
      constexpr u8 kMostPart = 48;
      good = d.U8(chunk + 4) < kMostPart && has >= needs && ValidChunk(d, start, has);
      data[chunk + 5] = 0xFF;  // nothing is unpacked yet
    }
    if (!good) {
      ++bad;
      Put16(data, at + 8, 0);
      Put16(data, at + 10, 1);
      Put16(data, at + 12, kStillFrames);
      Put16(data, at + 14, kStillFrames);
    }
    if (!d.Has(marksAt + size_t{d.U16(at + 16)} * 4, size_t{d.U16(at + 18)} * 4)) Put16(data, at + 18, 0);
  }
  if (bad > 0) log::Warn("SSX 3: {} of {} animations are damaged", bad, count);
  data.resize(data.size() + kPast);
  return true;
}

// ---- Which animations can stand for which: a table in the game's executable (D_00489D60)

constexpr u32 kVariantsAt = 0x489D60;  // in SLUS-207.72's memory

// ---- How the glow over an angry computer rider pulses (gAngerGlowAPulseA and the five after it, 0x488EA0 on)

void ReadAngerPulses(std::span<const u8> program, game::tAngerPulses& out) {
  const Bytes d(program);
  const auto read = [&](u32 address, std::span<float> table) {
    const size_t at = InProgram(d, address, table.size() * 4);
    for (size_t i = 0; at != 0 && i < table.size(); ++i) {
      const float v = d.F32(at + i * 4);
      if (std::isfinite(v)) table[i] = std::clamp(v, 0.0f, 10.0f);
    }
  };
  read(0x488EA0, out.AA), read(0x488F48, out.BA), read(0x488FF0, out.AB);
  read(0x489070, out.BB), read(0x4890F0, out.AC), read(0x489150, out.BC);
}

bool ReadVariants(std::span<const u8> program, game::tAnimVariantList& out) {
  const size_t count = std::size(out.AIDs);
  for (size_t i = 0; i < count; ++i) out.AIDs[i] = static_cast<int>(std::min<size_t>(i, game::kAID_Num - 1));
  const Bytes d(program);
  const size_t at = InProgram(d, kVariantsAt, count * 4);
  if (at == 0) return false;
  game::tAnimVariantList read;
  std::vector<bool> seen(game::kAID_Num);
  for (size_t i = 0; i < count; ++i) {
    const u32 id = d.U32(at + i * 4);
    if (id >= game::kAID_Num) return false;
    read.AIDs[i] = static_cast<int>(id);
    if (i > 0 && read.AIDs[i - 1] == read.AIDs[i]) continue;
    if (seen[id]) return false;  // what belongs together is together
    seen[id] = true;
  }
  out = read;
  return true;
}

// ---- Skeletons

tMdfBone& BoneOf(std::array<u8, SkeletonPart::kBoneBytes>& bytes) { return *reinterpret_cast<tMdfBone*>(bytes.data()); }

// The bones riding needs (cRider::loadRider).
constexpr const char* kBodyBones[] = {"hips", "lowerspine", "middlespine", "head", "handleft", "forearmleft", "bicepleft", "handright", "forearmright", "bicepright",
                                      "thighright", "shinright", "footright", "thighleft", "shinleft", "footleft"};
constexpr const char* kBoardBones[] = {"board_rootg", "board_childg"};

}  // namespace

bool MendSkeleton(Skeleton& skeleton, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  constexpr size_t kMostTogether = 64;  // a bit for each bone, and for each part with shapes (cAnimModel)
  constexpr size_t kMostShapes = 128, kMostShaped = 8, kMostChannels = 128;
  size_t bones = 0, shapes = 0, shaped = 0;
  const auto part = [&](int id) -> SkeletonPart* {
    const auto found = std::find_if(skeleton.parts.begin(), skeleton.parts.end(), [&](const SkeletonPart& p) { return p.id == id; });
    return found != skeleton.parts.end() ? &*found : nullptr;
  };
  for (SkeletonPart& p : skeleton.parts) {
    if (shaped == kMostShaped || shapes + p.shapes.size() > kMostShapes) p.shapes.clear();
    for (i32& s : p.shapes) s = std::clamp(s, 0, static_cast<i32>(p.shapes.size()) - 1);
    bones += p.bones.size(), shapes += p.shapes.size(), shaped += !p.shapes.empty();
  }
  if (bones + shaped > kMostTogether) return fail("the rider has too many bones");
  for (const auto& [id, names] : std::array{std::pair{kBodyPart, std::span<const char* const>(kBodyBones)}, std::pair{kBoardPart, std::span<const char* const>(kBoardBones)}}) {
    SkeletonPart* p = part(id);
    for (const char* name : names) {
      const auto is = [&](auto& bone) { return std::strncmp(BoneOf(bone).mName, name, sizeof(tMdfBone::mName)) == 0; };
      if (!p || std::none_of(p->bones.begin(), p->bones.end(), is)) return fail(std::string("the rider has no ") + name);
    }
  }
  size_t before = 0;
  for (SkeletonPart& p : skeleton.parts) {
    size_t channels = 0;
    for (size_t i = 0; i < p.bones.size(); ++i) {
      tMdfBone& b = BoneOf(p.bones[i]);
      b.mName[sizeof(b.mName) - 1] = 0;
      for (float* v : {b.mOffset, b.mQuaternion, b.mFlipOffsetScale}) {
        for (int k = 0; k < 4; ++k) {
          if (!std::isfinite(v[k]) || std::abs(v[k]) > 1e5f) v[k] = 0.0f;
        }
      }
      const float turn = ssx::same::Hypot(ssx::same::Hypot(b.mQuaternion[0], b.mQuaternion[1]), ssx::same::Hypot(b.mQuaternion[2], b.mQuaternion[3]));
      if (turn < 0.01f) b.mQuaternion[0] = b.mQuaternion[1] = b.mQuaternion[2] = 0.0f, b.mQuaternion[3] = 1.0f;
      for (u8& k : b.mFlipQuat) k &= 7;
      channels += ((b.mChanMask & 1) != 0 ? 3u : 0u) + ((b.mChanMask & 2) != 0 ? 3u : 0u);
      if (channels > kMostChannels) b.mChanMask &= static_cast<unsigned short>(~3u);
      // The body and the board are placed by their first bone, and everything else hangs from something before it.
      if (i == 0 && (p.id == kBodyPart || p.id == kBoardPart)) {
        b.mParentPartId = b.mParentId = -1;
        continue;
      }
      size_t from = 0;
      const SkeletonPart* of = nullptr;
      for (const SkeletonPart& q : skeleton.parts) {
        if (q.id == b.mParentPartId) of = &q;
        if (of) break;
        from += q.bones.size();
      }
      const bool good = of && b.mParentId >= 0 && static_cast<size_t>(b.mParentId) < of->bones.size() && from + static_cast<size_t>(b.mParentId) < before + i;
      if (!good) b.mParentPartId = kBodyPart, b.mParentId = 0;
    }
    for (size_t i = 0; i < p.bones.size(); ++i) {
      tMdfBone& b = BoneOf(p.bones[i]);
      const size_t flip = static_cast<size_t>(std::max<int>(b.mFlipSourceChanID, 0));
      if (b.mFlipSourceChanID < 0 || flip >= p.bones.size() || (BoneOf(p.bones[flip]).mChanMask & 3) != (b.mChanMask & 3)) b.mFlipSourceChanID = static_cast<short>(i);
    }
    before += p.bones.size();
  }
  for (const char* name : {"shinright", "footright", "shinleft", "footleft"}) {
    for (auto& bone : part(kBodyPart)->bones) {
      const tMdfBone& b = BoneOf(bone);
      if (std::strncmp(b.mName, name, sizeof(b.mName)) == 0 && std::abs(b.mOffset[0]) < 1.0f) return fail(std::string("the rider's ") + name + " has no length");
    }
  }
  return true;
}

std::recursive_mutex& AnimationLock() {
  static std::recursive_mutex lock;
  return lock;
}

struct RiderMoves::Library {
  std::vector<u8> clips, still;
  std::unique_ptr<game::cAdfDataSource> source, stillSource;
  game::cGameAnimMap names;
  game::tAnimVariantList variants;
  game::tAngerPulses anger;
  game::cAIAnimEventMap events;
  game::cAnimDataBase data;  // last, so that it goes first: it gives back what it unpacked of the sources
  size_t found = 0;
};

RiderMoves::RiderMoves(std::vector<u8> clips, std::span<const u8> program, Skeleton skeleton, const Build& build)
    : skeleton_(std::move(skeleton)), build_(build) {
  const std::lock_guard lock(AnimationLock());
  library_ = std::make_unique<Library>();
  Library& l = *library_;
  l.still = StillClip();
  l.stillSource = std::make_unique<game::cAdfDataSource>(l.still.data());
  constexpr unsigned char kFile = 0, kStill = 1;
  l.data.addSource(kStill, l.stillSource.get());
  l.names.initMap();
  l.clips = std::move(clips);
  if (!l.clips.empty() && MendClips(l.clips)) {
    l.source = std::make_unique<game::cAdfDataSource>(l.clips.data());
    l.data.addSource(kFile, l.source.get());
    l.names.addSource(kFile, l.source.get());
  }
  // What the file doesn't have is stood still for.
  for (game::tAnimID& id : l.names.GameAnimMap) {
    if (id.SourceID != kFile) id = game::tAnimID(kStill, 0);
    else ++l.found;
  }
  ReadAngerPulses(program, l.anger);
  if (!ReadVariants(program, l.variants) && l.source) log::Warn("SSX 3: the game's program doesn't say which animations go together");
  game::cAIAnimEventMap::Variants = &l.variants;
  l.events.initMaps();
  game::cAIAnimEventMap::Variants = nullptr;
}

RiderMoves::~RiderMoves() {
  const std::lock_guard lock(AnimationLock());
  if (game::cRiderAnimBase::AIAnimEventMap == &library_->events) game::cRiderAnimBase::AIAnimEventMap = nullptr;
  library_.reset();
}

const game::tAngerPulses& RiderMoves::AngerPulses() const { return library_->anger; }

size_t RiderMoves::InFile() const { return library_->source ? static_cast<size_t>(library_->source->getNumAnims()) : 0; }
size_t RiderMoves::Clips() const { return library_->found; }

void RiderMoves::Use() const {
  game::cAnimDataBase::TheAnimDataBase = &library_->data;
  game::cGameAnimMap::TheGameAnimMap = &library_->names;
  game::cRiderAnimBase::AIAnimEventMap = &library_->events;
}

std::shared_ptr<const RiderMoves> PlainMoves() {
  // Standing on the board, in centimetres: x to the right, y ahead, z up.
  Skeleton s;
  const auto add = [&](SkeletonPart& part, const char* name, int parent, online::Vec3 from, float turnAxisY, float turnAxisZ) {
    tMdfBone b{};
    std::strncpy(b.mName, name, sizeof(b.mName) - 1);
    b.mParentPartId = static_cast<short>(parent < 0 ? -1 : part.id);
    b.mParentId = static_cast<short>(parent);
    b.mFlipSourceChanID = static_cast<short>(part.bones.size());
    for (u8 k = 0; k < 4; ++k) b.mFlipQuat[k] = k, b.mFlipOffsetScale[k] = 1.0f;
    b.mOffset[0] = from.x, b.mOffset[1] = from.y, b.mOffset[2] = from.z, b.mOffset[3] = 1.0f;
    b.mQuaternion[1] = ssx::same::Sin(turnAxisY * 0.5f), b.mQuaternion[2] = ssx::same::Sin(turnAxisZ * 0.5f);
    b.mQuaternion[3] = ssx::same::Cos((turnAxisY + turnAxisZ) * 0.5f);
    std::array<u8, SkeletonPart::kBoneBytes> bytes;
    std::memcpy(bytes.data(), &b, bytes.size());
    part.bones.push_back(bytes);
    return static_cast<int>(part.bones.size()) - 1;
  };
  constexpr float kQuarter = 1.5707963f;
  SkeletonPart body{.id = kBodyPart};
  const int hips = add(body, "hips", -1, {0, 0, 75}, 0, 0);
  const int low = add(body, "lowerspine", hips, {0, 0, 6}, 0, 0), middle = add(body, "middlespine", low, {0, 0, 12}, 0, 0);
  add(body, "head", middle, {0, 2, 30}, 0, 0);
  for (const bool left : {true, false}) {
    const float side = left ? 1.0f : -1.0f;  // the left foot is in front
    const int upper = add(body, left ? "bicepleft" : "bicepright", middle, {0, 18 * side, 16}, 0, 0);
    const int lower = add(body, left ? "forearmleft" : "forearmright", upper, {0, 12 * side, -16}, 0, 0);
    add(body, left ? "handleft" : "handright", lower, {0, 8 * side, -14}, 0, 0);
    // A leg's bones lie along their own x.
    const int thigh = add(body, left ? "thighleft" : "thighright", hips, {0, 14 * side, -2}, kQuarter, 0);
    const int shin = add(body, left ? "shinleft" : "shinright", thigh, {36, 0, 0}, 0, 0);
    add(body, left ? "footleft" : "footright", shin, {36, 0, 0}, -kQuarter, 0);
  }
  SkeletonPart board{.id = kBoardPart};
  const int root = add(board, "board_rootg", -1, {}, 0, kQuarter);  // its x is along it
  add(board, "board_childg", root, {}, 0, 0);
  s.parts = {std::move(body), std::move(board)};
  std::string error;
  if (!MendSkeleton(s, &error)) log::Error("SSX 3: the plain rider: {}", error);
  return std::make_shared<RiderMoves>(std::vector<u8>{}, std::span<const u8>{}, std::move(s), Build{});
}

}  // namespace ssx::online::ssx3
