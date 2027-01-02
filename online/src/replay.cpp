#include "ssx/online/replay.h"

#include "ssx/core/sha1.h"
#include "ssx/net/session.h"
#include "ssx/net/wire.h"
#include "ssx/online/outfit.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace ssx::online {
namespace {

constexpr std::string_view kMagic = "SSXRPLAY";
// Goes up as well when the others would be somewhere else for the same words of them (RemoteRider), which no game's number says.
// Those from before are still read, but are of no riding there is now, so that they are marked as old and shown from their saved places.
constexpr u16 kVersion = 3, kOldest = 1;
constexpr size_t kLongestId = 200, kLongestName = 100;
constexpr double kLongestClock = 24 * 60 * 60.0;  // seconds
using Kind = Tape::Heard::Kind;

bool Fail(std::string* error, const char* why) {
  if (error) *error = why;
  return false;
}

Sha1::Digest Sum(std::span<const u8> data) {
  Sha1 sum;
  sum.Update(data.data(), data.size());
  return sum.Finish();
}

bool SoundClock(double v) { return std::isfinite(v) && std::abs(v) <= kLongestClock; }

bool ReadInfo(net::Reader& r, ReplayInfo& out) {
  for (std::string* text : {&out.gameId, &out.courseId, &out.characterId}) *text = r.Text();
  const u8 kind = r.U8();
  out.mirrored = r.U8() != 0;
  out.when = static_cast<i64>(r.U64());
  out.riding.game = r.U32(), out.riding.course = r.U32();
  const size_t results = r.U8();
  if (!r.Ok() || kind >= static_cast<u8>(EventKind::Count) || results > kMostOpponentsKept + 1 || out.gameId.size() > kLongestId || out.courseId.size() > kLongestId || out.characterId.size() > kLongestId) return false;
  out.kind = static_cast<EventKind>(kind);
  for (size_t i = 0; i < results; ++i) {
    ReplayResult& p = out.results.emplace_back();
    p.name = r.Text(), p.characterId = r.Text();
    const u8 is = r.U8();
    p.me = is & 1, p.left = is & 2, p.out = is & 4;
    const double time = std::bit_cast<double>(r.U64());
    if (is & 8) p.time = time;
    p.points = r.U32();
    if (!r.Ok() || p.name.size() > kLongestName || p.characterId.size() > kLongestId || !SoundClock(time) || time < 0.0) return false;
  }
  return true;
}

}  // namespace

std::string RaceFileName(const std::string& ghostName) { return ghostName + ".race"; }

std::vector<u8> WriteReplay(const Replay& replay) {
  std::vector<u8> out;
  net::Writer w(out);
  w.Bytes({reinterpret_cast<const u8*>(kMagic.data()), kMagic.size()});
  w.U16(kVersion);
  const Ghost& run = replay.run;
  for (const std::string* text : {&run.gameId, &run.courseId, &run.characterId}) w.Text(*text);
  w.U8(static_cast<u8>(run.rules.kind)), w.U8(run.rules.mirrored);
  w.U64(static_cast<u64>(run.when));
  w.U32(run.riding.game), w.U32(run.riding.course);
  w.U8(static_cast<u8>(replay.results.size()));
  for (const ReplayResult& p : replay.results) {
    w.Text(p.name), w.Text(p.characterId);
    w.U8(static_cast<u8>((p.me ? 1 : 0) | (p.left ? 2 : 0) | (p.out ? 4 : 0) | (p.time ? 8 : 0)));
    w.U64(std::bit_cast<u64>(p.time.value_or(0.0)));
    w.U32(p.points);
  }

  const std::vector<u8> ghost = WriteGhost(run);
  w.U32(static_cast<u32>(ghost.size()));
  w.Bytes(ghost);

  const Tape& tape = replay.tape;
  w.U8(tape.me), w.U8(tape.host), w.U16(tape.toFinish);
  w.U64(std::bit_cast<u64>(tape.startedAt));
  w.U8(static_cast<u8>(tape.riders.size()));
  for (const Tape::Rider& r : tape.riders) {
    w.U8(r.id), w.U8(static_cast<u8>((r.computer ? 1 : 0) | (r.hosted ? 2 : 0)));
    w.Text(r.name), w.Text(r.characterId), w.Text(r.outfit);
  }
  w.U32(static_cast<u32>(tape.heard.size()));
  u32 step = 0;
  for (const Tape::Heard& h : tape.heard) {
    w.U8(static_cast<u8>(h.kind)), w.U8(h.who);
    w.U32(h.step - step);
    step = h.step;
    if (h.kind == Kind::Word) w.U64(std::bit_cast<u64>(h.clock)), w.U64(std::bit_cast<u64>(h.now)), w.F32(h.left), w.U32(h.points);
    if (h.kind == Kind::Done) w.U64(std::bit_cast<u64>(h.clock)), w.U32(h.points);
    if (h.kind == Kind::Blow) w.U8(h.to);
    if (h.kind == Kind::Word || h.kind == Kind::Links || h.kind == Kind::Blow) w.U16(static_cast<u16>(h.data.size())), w.Bytes(h.data);
  }
  w.Bytes(Sum(out));
  return out;
}

bool ReadReplayInfo(std::span<const u8> start, ReplayInfo& out) {
  if (start.size() < kMagic.size() || !std::equal(kMagic.begin(), kMagic.end(), start.begin())) return false;
  net::Reader r(start.subspan(kMagic.size()));
  const u16 version = r.U16();
  if (version < kOldest || version > kVersion) return false;
  ReplayInfo info;
  if (!ReadInfo(r, info)) return false;
  if (version != kVersion) info.riding = {.game = 0, .course = 0};
  (void)r.U32();  // the ghost's size
  if (r.Ok()) info.madeBy = GhostMadeBy(r.Rest());
  out = std::move(info);
  return true;
}

bool ReadReplay(std::span<const u8> file, Replay& out, std::string* error) {
  constexpr size_t kSum = std::tuple_size_v<Sha1::Digest>;
  constexpr const char* kNonsense = "it makes no sense";
  if (file.size() < kMagic.size() + kSum || !std::equal(kMagic.begin(), kMagic.end(), file.begin())) return Fail(error, "it isn't a replay");
  const std::span<const u8> body = file.first(file.size() - kSum);
  if (const Sha1::Digest sum = Sum(body); !std::equal(sum.begin(), sum.end(), file.end() - kSum)) return Fail(error, "the file is damaged");
  net::Reader r(body.subspan(kMagic.size()));
  const u16 version = r.U16();
  if (version < kOldest || version > kVersion) return Fail(error, "it is from another version of SSX Universe");
  ReplayInfo info;
  if (!ReadInfo(r, info)) return Fail(error, kNonsense);
  Replay replay;
  replay.results = std::move(info.results);
  if (const size_t size = r.U32(); !r.Ok() || size > body.size() || !ReadGhost(r.Bytes(size), replay.run, error)) return Fail(error, kNonsense);
  if (replay.run.rules.kind == EventKind::Freeride) return Fail(error, kNonsense);
  if (version != kVersion) replay.run.riding = {.game = 0, .course = 0};
  // Files up to 0.0.4 only have them among the results.
  for (const ReplayResult& p : replay.results) {
    if (p.me && p.time) replay.run.time = *p.time, replay.run.points = p.points;
  }

  Tape& tape = replay.tape;
  tape.me = r.U8(), tape.host = r.U8() != 0;
  tape.toFinish = r.U16();
  tape.startedAt = std::bit_cast<double>(r.U64());
  const size_t riders = r.U8();
  if (!r.Ok() || riders > kMostOpponentsKept || tape.me == net::kNobody || !SoundClock(tape.startedAt) || tape.startedAt > 60.0 || tape.startedAt < -60.0) return Fail(error, kNonsense);
  const auto known = [&](u8 id) { return std::any_of(tape.riders.begin(), tape.riders.end(), [&](const Tape::Rider& o) { return o.id == id; }); };
  for (size_t i = 0; i < riders; ++i) {
    Tape::Rider rider;
    rider.id = r.U8();
    const u8 is = r.U8();
    rider.computer = is & 1, rider.hosted = is & 2;
    rider.name = r.Text(), rider.characterId = r.Text(), rider.outfit = r.Text();
    if (!r.Ok() || rider.id == net::kNobody || rider.id == tape.me || known(rider.id) || (rider.hosted && !rider.computer) || rider.name.size() > kLongestName || rider.characterId.size() > kLongestId || !ValidOutfit(rider.outfit)) return Fail(error, kNonsense);
    tape.riders.push_back(std::move(rider));
  }
  const size_t count = r.U32();
  u32 step = 0;
  for (size_t i = 0; i < count && r.Ok(); ++i) {
    Tape::Heard h;
    const u8 kind = r.U8();
    h.kind = static_cast<Kind>(kind);
    h.who = r.U8();
    const u32 later = r.U32();
    if (kind >= static_cast<u8>(Kind::Count) || later > kLongestGhost - step) return Fail(error, kNonsense);
    h.step = step += later;
    if (h.kind == Kind::Word) h.clock = std::bit_cast<double>(r.U64()), h.now = std::bit_cast<double>(r.U64()), h.left = r.F32(), h.points = r.U32();
    if (h.kind == Kind::Done) h.clock = std::bit_cast<double>(r.U64()), h.points = r.U32();
    if (h.kind == Kind::Blow) h.to = r.U8();
    if (h.kind == Kind::Word || h.kind == Kind::Links || h.kind == Kind::Blow) {
      const size_t size = r.U16();
      if (size > net::kMaxMessage) return Fail(error, kNonsense);
      const std::span<const u8> data = r.Bytes(size);
      h.data.assign(data.begin(), data.end());
    }
    const bool fits = h.kind == Kind::Camera || h.kind == Kind::Took || (h.kind == Kind::Watch ? h.who <= riders : known(h.who) && (h.kind != Kind::Blow || h.to == tape.me || known(h.to)));
    if (!fits || !SoundClock(h.clock) || !SoundClock(h.now) || (h.kind == Kind::Done && h.clock < 0.0)) return Fail(error, kNonsense);
    tape.heard.push_back(std::move(h));
  }
  if (!r.Ok() || !r.AtEnd()) return Fail(error, kNonsense);
  out = std::move(replay);
  return true;
}

}  // namespace ssx::online
