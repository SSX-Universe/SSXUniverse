#include "ssx/online/ghost.h"

#include "ssx/core/sha1.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace ssx::online {
namespace {

constexpr std::string_view kMagic = "SSXGHOST";
constexpr u16 kVersion = 6;  // 1 had no player, 2 no conditions, sums or program, 3 no boards of others in outfits, 4 no riding, 5 none in a party
constexpr u16 kAloneVersion = 5;  // what a run that wasn't in one is still written as, which earlier programs can read
constexpr double kMostStartedAt = 60.0;  // seconds either way of a party's go
constexpr float kStick = 32767.0f;
constexpr size_t kMostLayouts = 1000, kLongestText = 4000;
constexpr u32 kButtons = (1u << static_cast<u32>(PadButton::Count)) - 1;

i16 Short(float v) { return static_cast<i16>(std::lround(std::clamp(std::isfinite(v) ? v : 0.0f, -1.0f, 1.0f) * kStick)); }
float Long(i16 v) { return static_cast<float>(std::max<i16>(v, -32767)) / kStick; }

// A controller as the file has it: the sticks and triggers, then the buttons.
struct Held {
  i16 axes[6] = {};
  u16 buttons = 0;
  bool operator==(const Held&) const = default;
};
static_assert(static_cast<u32>(PadButton::Count) <= 16);

Held HeldOf(const RideInput& in) {
  return {{Short(in.left.x), Short(in.left.y), Short(in.right.x), Short(in.right.y), Short(in.leftTrigger), Short(in.rightTrigger)}, static_cast<u16>(in.buttons & kButtons)};
}

RideInput InputOf(const Held& h) {
  RideInput in;
  in.left = {Long(h.axes[0]), Long(h.axes[1])};
  in.right = {Long(h.axes[2]), Long(h.axes[3])};
  in.leftTrigger = Long(h.axes[4]), in.rightTrigger = Long(h.axes[5]);
  in.buttons = h.buttons & kButtons;
  return in;
}

bool Fail(std::string* error, const char* why) {
  if (error) *error = why;
  return false;
}

Sha1::Digest Sum(std::span<const u8> data) {
  Sha1 sum;
  sum.Update(data.data(), data.size());
  return sum.Finish();
}

}  // namespace

RideInput Quantised(RideInput input) {
  const RideInput held = InputOf(HeldOf(input));
  input.left = held.left, input.right = held.right;
  input.leftTrigger = held.leftTrigger, input.rightTrigger = held.rightTrigger;
  input.buttons = held.buttons;
  return input;
}

Ghost::Condition Ghost::ConditionOf(const RiderState& after, u16 others) {
  const int is = (after.inAir ? Condition::kInAir : 0) | (after.fallen ? Condition::kFallen : 0) | (after.onRail ? Condition::kOnRail : 0) | (after.fade > 0.0f ? Condition::kPutBack : 0);
  return {after.velocity, static_cast<u8>(is), after.points, after.doing, others};
}

// FNV-1a, folded.
u16 Ghost::SumOf(const RiderState& after, u16 before) {
  u32 sum = 2166136261u;
  const auto add = [&](u32 v) {
    for (int shift = 0; shift < 32; shift += 8) sum = (sum ^ (v >> shift & 0xFF)) * 16777619u;
  };
  add(before);
  for (const Vec3& v : {after.board.offset, after.board.x, after.board.y, after.velocity}) {
    for (const float f : {v.x, v.y, v.z}) add(std::bit_cast<u32>(f));
  }
  add(ConditionOf(after, 0).is);
  add(after.points);
  return static_cast<u16>(sum >> 16 ^ sum);
}

void Ghost::Note(const RideInput& input, const RiderState& after, u16 others) {
  if (inputs.size() % kMarkEvery == 0) marks.push_back(after.board), conditions.push_back(ConditionOf(after, others));
  sums.push_back(SumOf(after));
  inputs.push_back(Quantised(input));
  inputs.back().phase = {}, inputs.back().waits = 0.0f;
}

const std::string& Ghost::LayoutAt(size_t step) const {
  static const std::string kNone;
  const std::string* at = &kNone;
  for (const auto& [from, layout] : layouts) {
    if (from <= step) at = &layout;
  }
  return *at;
}

std::optional<float> Ghost::Apart(size_t step, const RiderState& after) const {
  if (step % kMarkEvery != 0 || step / kMarkEvery >= marks.size()) return std::nullopt;
  return Length(after.board.offset - marks[step / kMarkEvery].offset);
}

// Along a curve through the marks that keeps to how fast they went there.
std::optional<RiderState> Ghost::At(size_t step) const {
  constexpr float kPutElsewhere = 20.0f;  // m between two marks: nobody is as fast
  const size_t k = step / kMarkEvery;
  if (step >= inputs.size() || k >= marks.size()) return std::nullopt;
  const size_t next = std::min(k + 1, marks.size() - 1);
  const float span = static_cast<float>(kMarkEvery) / static_cast<float>(stepsPerSecond), t = static_cast<float>(step % kMarkEvery) / static_cast<float>(kMarkEvery);
  const auto speed = [&](size_t mark) {
    if (mark < conditions.size()) return conditions[mark].velocity;
    const size_t from = mark ? mark - 1 : 0, to = std::min(mark + 1, marks.size() - 1);
    const Vec3 way = marks[to].offset - marks[from].offset;
    return to == from || Length(way) > kPutElsewhere ? Vec3{} : way * (1.0f / (span * static_cast<float>(to - from)));
  };
  const auto state = [&](size_t mark) {
    RiderState s;
    s.board = marks[mark], s.velocity = speed(mark);
    if (mark < conditions.size()) {
      const Condition& c = conditions[mark];
      s.inAir = c.is & Condition::kInAir, s.fallen = c.is & Condition::kFallen, s.onRail = c.is & Condition::kOnRail, s.fade = c.is & Condition::kPutBack ? 1.0f : 0.0f;
      s.points = c.points;
    }
    return s;
  };
  const RiderState from = state(k), to = state(next);
  if (next == k) {  // the last few steps
    RiderState at = from;
    at.board.offset = from.board.offset + from.velocity * (span * t);
    return at;
  }
  if (t == 0.0f || Length(to.board.offset - from.board.offset) > kPutElsewhere) return from;
  RiderState at = Between(from, to, t);
  const float t2 = t * t, t3 = t2 * t;
  at.board.offset = from.board.offset * (2 * t3 - 3 * t2 + 1) + from.velocity * (span * (t3 - 2 * t2 + t)) + to.board.offset * (3 * t2 - 2 * t3) + to.velocity * (span * (t3 - t2));
  at.velocity = from.velocity * (1.0f - t) + to.velocity * t;
  at.inAir = from.inAir, at.fallen = from.fallen, at.onRail = from.onRail, at.fade = from.fade, at.points = from.points;
  return at;
}

void GhostCheck::Step(const Ghost& run, size_t step, const RiderState& after, u16 others) {
  if (!parted_ && step < run.sums.size() && Ghost::SumOf(after) != run.sums[step]) parted_ = step;
  const size_t mark = step / Ghost::kMarkEvery;
  if (step % Ghost::kMarkEvery != 0 || mark >= run.marks.size() || mark >= run.conditions.size()) return;
  if (!othersParted_ && run.conditions[mark].others != others) othersParted_ = step;
  if (differences_.size() > kMost) return;
  if (!parted_) differences_.clear();  // only the last one before
  differences_.push_back({step, run.marks[mark], after.board, run.conditions[mark], Ghost::ConditionOf(after, others)});
}

void GhostTrack::Keep(const RiderState& after) {
  if (steps_++ % every_ != 0) return;
  if (poses_.size() == kMost) {
    for (size_t i = 1; 2 * i < poses_.size(); ++i) poses_[i] = std::move(poses_[2 * i]);
    poses_.resize((poses_.size() + 1) / 2);
    every_ *= 2;
  }
  poses_.push_back({after.bones, after.shapes, after.board, after.seen});
}

std::optional<RiderState> GhostTrack::At(double step) const {
  if (poses_.empty() || step > static_cast<double>(steps_)) return std::nullopt;
  const double at = std::max(step, 0.0) / every_;
  const size_t from = std::min(static_cast<size_t>(at), poses_.size() - 1), to = std::min(from + 1, poses_.size() - 1);
  const auto state = [&](const Pose& p) {
    RiderState s;
    s.bones = p.bones, s.shapes = p.shapes, s.board = p.board, s.seen = p.seen;
    return s;
  };
  return Between(state(poses_[from]), state(poses_[to]), static_cast<float>(std::min(at - static_cast<double>(from), 1.0)));
}

// The controller is kept as what changes: how many steps it stays as it is, then which parts are new, a bit each, and those.
std::vector<u8> WriteGhost(const Ghost& ghost) {
  std::vector<u8> out;
  net::Writer w(out);
  w.Bytes({reinterpret_cast<const u8*>(kMagic.data()), kMagic.size()});
  w.U16(ghost.party ? kVersion : kAloneVersion);
  for (const std::string* text : {&ghost.gameId, &ghost.courseId, &ghost.characterId, &ghost.outfit}) w.Text(*text);
  w.U8(static_cast<u8>(ghost.rules.kind));
  w.U8(ghost.rules.mirrored);
  w.Text(WriteChoices(ghost.rules.choices));
  w.U32(ghost.rules.seed);
  w.U16(static_cast<u16>(ghost.opponents.size()));
  for (const std::string& opponent : ghost.opponents) w.Text(opponent);
  w.U16(static_cast<u16>(ghost.stepsPerSecond));
  w.U64(std::bit_cast<u64>(ghost.time));
  w.U32(ghost.points);
  w.U64(static_cast<u64>(ghost.when));
  w.Text(ghost.player);
  w.Text(ghost.madeBy);
  w.U32(ghost.riding.game), w.U32(ghost.riding.course);
  if (ghost.party) w.U64(std::bit_cast<u64>(ghost.party->startedAt)), w.U8(static_cast<u8>(ghost.party->place));
  w.U16(static_cast<u16>(ghost.layouts.size()));
  for (const auto& [from, layout] : ghost.layouts) w.U32(from), w.Text(layout);

  w.U32(static_cast<u32>(ghost.inputs.size()));
  Held was;
  for (size_t i = 0; i < ghost.inputs.size();) {
    const Held now = HeldOf(ghost.inputs[i]);
    size_t same = 1;
    while (i + same < ghost.inputs.size() && same < 0xFFFF && HeldOf(ghost.inputs[i + same]) == now) ++same;
    u8 changed = now.buttons != was.buttons ? 0x40 : 0;
    for (int a = 0; a < 6; ++a) changed |= now.axes[a] != was.axes[a] ? 1 << a : 0;
    if (same > 1) changed |= 0x80;  // else it is just the one step
    w.U8(changed);
    if (same > 1) w.U16(static_cast<u16>(same));
    for (int a = 0; a < 6; ++a) {
      if (changed >> a & 1) w.U16(static_cast<u16>(now.axes[a]));
    }
    if (changed & 0x40) w.U16(now.buttons);
    was = now;
    i += same;
  }
  for (const Placement& mark : ghost.marks) {  // as many as the steps have
    w.F32(mark.offset.x), w.F32(mark.offset.y), w.F32(mark.offset.z);
    for (const float v : {mark.x.x, mark.x.y, mark.x.z, mark.y.x, mark.y.y, mark.y.z}) w.U16(static_cast<u16>(Short(v)));
  }
  const bool whole = ghost.conditions.size() == ghost.marks.size() && ghost.sums.size() == ghost.inputs.size();  // one of an older file has none
  w.U8(whole);
  if (whole) {
    for (const Ghost::Condition& c : ghost.conditions) {
      w.F32(c.velocity.x), w.F32(c.velocity.y), w.F32(c.velocity.z);
      w.U8(c.is), w.U32(c.points), w.U32(c.doing), w.U16(c.others);
    }
    for (const u16 sum : ghost.sums) w.U16(sum);
  }
  const Sha1::Digest sum = Sum(out);
  w.Bytes(sum);
  return out;
}

std::string GhostMadeBy(std::span<const u8> start) {
  if (start.size() < kMagic.size() || !std::equal(kMagic.begin(), kMagic.end(), start.begin())) return {};
  net::Reader r(start.subspan(kMagic.size()));  // in the order of ReadGhost
  if (const u16 version = r.U16(); version < 3 || version > kVersion) return {};
  for (int i = 0; i < 4; ++i) (void)r.Text();
  (void)r.U8(), (void)r.U8(), (void)r.Text(), (void)r.U32();
  for (size_t opponents = r.U16(); opponents > 0 && r.Ok(); --opponents) (void)r.Text();
  (void)r.U16(), (void)r.U64(), (void)r.U32(), (void)r.U64();
  (void)r.Text();
  std::string by = r.Text();
  return r.Ok() ? by : std::string();
}

std::string VersionNumber(std::string_view madeBy) {
  constexpr size_t kLongest = 12;
  const std::string_view number = madeBy.substr(0, std::min(madeBy.find(' '), madeBy.size()));
  const bool is = !number.empty() && number.size() <= kLongest && std::all_of(number.begin(), number.end(), [](char c) { return (c >= '0' && c <= '9') || c == '.'; });
  return is ? std::string(number) : std::string();
}

bool ReadGhost(std::span<const u8> file, Ghost& out, std::string* error) {
  constexpr size_t kSum = std::tuple_size_v<Sha1::Digest>;
  if (file.size() < kMagic.size() + kSum || !std::equal(kMagic.begin(), kMagic.end(), file.begin())) return Fail(error, "it isn't a ghost");
  const std::span<const u8> body = file.first(file.size() - kSum);
  if (const Sha1::Digest sum = Sum(body); !std::equal(sum.begin(), sum.end(), file.end() - kSum)) return Fail(error, "the file is damaged");
  net::Reader r(body.subspan(kMagic.size()));
  const u16 version = r.U16();
  if (version < 1 || version > kVersion) return Fail(error, "it is from another version of SSX Universe");
  Ghost g;
  for (std::string* text : {&g.gameId, &g.courseId, &g.characterId, &g.outfit}) {
    *text = r.Text();
    if (text->size() > kLongestText) return Fail(error, "it makes no sense");
  }
  const u8 kind = r.U8();
  g.rules.kind = static_cast<EventKind>(kind);
  g.rules.mirrored = r.U8() != 0;
  g.rules.choices = ReadChoices(r.Text());
  g.rules.seed = r.U32();
  const size_t opponents = r.U16();
  if (kind >= static_cast<u8>(EventKind::Count)) return Fail(error, "it makes no sense");
  if (opponents > kMostOpponentsKept) return Fail(error, "it has too many opponents");
  for (size_t i = 0; i < opponents && r.Ok(); ++i) g.opponents.push_back(r.Text());
  g.stepsPerSecond = r.U16();
  g.time = std::bit_cast<double>(r.U64());
  g.points = r.U32();
  g.when = static_cast<i64>(r.U64());
  if (version >= 2) g.player = r.Text();
  if (version >= 3) g.madeBy = r.Text();
  if (version >= 5) g.riding.game = r.U32(), g.riding.course = r.U32();
  if (version >= 6) {
    Ghost::InParty in{std::bit_cast<double>(r.U64())};
    in.place = r.U8();
    if (!std::isfinite(in.startedAt) || std::abs(in.startedAt) > kMostStartedAt || in.place > g.opponents.size()) return Fail(error, "it makes no sense");
    g.party = in;
  }
  if (g.player.size() > kLongestText || g.madeBy.size() > kLongestText) return Fail(error, "it makes no sense");
  const size_t layouts = r.U16();
  if (g.stepsPerSecond == 0 || !std::isfinite(g.time) || g.time < 0.0 || g.time > static_cast<double>(kLongestGhost) || layouts > kMostLayouts) return Fail(error, "it makes no sense");
  for (size_t i = 0; i < layouts && r.Ok(); ++i) {
    const u32 from = r.U32();
    g.layouts.emplace_back(from, r.Text());
  }

  const size_t steps = r.U32();
  if (!r.Ok() || steps == 0 || steps > kLongestGhost) return Fail(error, "it makes no sense");
  Held held;
  while (g.inputs.size() < steps && r.Ok()) {
    const u8 changed = r.U8();
    const size_t same = changed & 0x80 ? r.U16() : 1;
    for (int a = 0; a < 6; ++a) {
      if (changed >> a & 1) held.axes[a] = static_cast<i16>(r.U16());
    }
    if (changed & 0x40) held.buttons = r.U16();
    if (same == 0 || same > steps - g.inputs.size()) return Fail(error, "it makes no sense");
    g.inputs.insert(g.inputs.end(), same, InputOf(held));
  }
  for (size_t i = 0; i < steps && r.Ok(); i += Ghost::kMarkEvery) {
    Placement mark;
    mark.offset.x = r.F32(), mark.offset.y = r.F32(), mark.offset.z = r.F32();
    for (float* v : {&mark.x.x, &mark.x.y, &mark.x.z, &mark.y.x, &mark.y.y, &mark.y.z}) *v = Long(static_cast<i16>(r.U16()));
    mark.z = Cross(mark.x, mark.y);
    if (!std::isfinite(mark.offset.x) || !std::isfinite(mark.offset.y) || !std::isfinite(mark.offset.z)) return Fail(error, "it makes no sense");
    g.marks.push_back(mark);
  }
  if (version >= 3 && r.U8() != 0) {
    for (size_t i = 0; i < g.marks.size() && r.Ok(); ++i) {
      Ghost::Condition c;
      c.velocity.x = r.F32(), c.velocity.y = r.F32(), c.velocity.z = r.F32();
      c.is = r.U8(), c.points = r.U32(), c.doing = r.U32(), c.others = r.U16();
      if (!std::isfinite(c.velocity.x) || !std::isfinite(c.velocity.y) || !std::isfinite(c.velocity.z) || c.is > Ghost::Condition::kAll) return Fail(error, "it makes no sense");
      g.conditions.push_back(c);
    }
    for (size_t i = 0; i < steps && r.Ok(); ++i) g.sums.push_back(r.U16());
  }
  if (!r.Ok() || !r.AtEnd()) return Fail(error, "it makes no sense");
  out = std::move(g);
  return true;
}

}  // namespace ssx::online
