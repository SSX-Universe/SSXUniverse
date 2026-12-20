#include "scripts.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online::ssx3 {
namespace {

constexpr u32 kFormat = 0x1000;
constexpr u32 kNone = 0xFFFFFFFF;
// Far more than any of the game's programs takes to run once; a damaged one may never end.
constexpr u32 kMaxSteps = 20000;

struct Value {
  enum class Kind : u8 { Nil, Int, Float };
  Kind kind = Kind::Nil;
  double number = 0.0;

  static Value Int(i32 v) { return {Kind::Int, static_cast<double>(v)}; }
  static Value Float(float v) { return {Kind::Float, static_cast<double>(v)}; }
  static Value Bool(bool v) { return Int(v ? 1 : 0); }
  bool True() const { return kind != Kind::Nil && number != 0.0; }
};

i32 ToInt(double v) {
  if (!(v > -2147483648.0)) return INT32_MIN;
  return v < 2147483647.0 ? static_cast<i32>(v) : INT32_MAX;
}

Value Number(const Value& a, const Value& b, double result) {
  const bool whole = a.kind == Value::Kind::Int && b.kind == Value::Kind::Int;
  return whole ? Value::Int(ToInt(result)) : Value::Float(static_cast<float>(result));
}

const ScriptCall::Argument* Find(const ScriptCall& call, u32 index) {
  for (size_t i = call.arguments.size(); i-- > 0;) {
    if (call.arguments[i].index == index) return &call.arguments[i];
  }
  return nullptr;
}

// The functions that only ask something, by the game's numbers.
constexpr u32 kMission = 40, kIsGameMode = 43, kHasActiveObject = 52, kRandom = 77, kIsIconEnabled = 99;

// Which argument says what object a call is about; without it, it is the one whose program it is.
u32 ObjectArgument(ScriptFunction f) {
  switch (f) {
    case ScriptFunction::MakeParticle:
    case ScriptFunction::AddParticle: return 54;
    case ScriptFunction::MultiParticleInst: return 1;
    default: return 0;
  }
}

}  // namespace

float ScriptCall::F(u32 index, float standard) const {
  const Argument* a = Find(*this, index);
  return a ? static_cast<float>(a->value) : standard;
}

i32 ScriptCall::I(u32 index, i32 standard) const {
  const Argument* a = Find(*this, index);
  return a ? ToInt(a->value) : standard;
}

bool ScriptCall::Given(u32 index) const { return Find(*this, index) != nullptr; }

class SceneScripts::Machine {
public:
  Machine(SceneScripts& scene, const Bytes& file) : scene_(scene), d_(file) {}

  // Runs the program at `chunk` for an object. With `sharedOnly`, only the definitions of shared effects count.
  void Run(size_t chunk, u32 object, bool sharedOnly) {
    if (!d_.Has(chunk, 16)) return;
    const size_t functions = chunk + d_.U32(chunk + 4), code = chunk + 16;
    if (functions < code || !d_.Has(functions, 16)) return;
    const u32 count = static_cast<u32>((functions - code) / 4);
    u32 pc = d_.U32(functions + 4);
    std::array<Value, 256> r;
    std::vector<ScriptCall::Argument> arguments;
    const auto push = [&](u32 index, const Value& v) {
      if (arguments.size() < 1024) arguments.push_back({index, v.number});
    };
    const auto next = [&] { return pc < count ? d_.U32(code + size_t{pc++} * 4) : 0u; };
    const auto real = [](u32 bits) {
      float v;
      std::memcpy(&v, &bits, sizeof(v));
      return std::isfinite(v) ? v : 0.0f;
    };
    for (u32 step = 0; step < kMaxSteps && pc < count; ++step) {
      const u32 word = next();
      const u32 op = word & 0xFF, a = (word >> 8) & 0xFF, b = (word >> 16) & 0xFF, c = word >> 24, target = word >> 16;
      const double x = r[b].number, y = r[c].number;
      switch (op) {
        case 0: pc = target; break;
        case 1: if (r[a].True()) pc = target; break;
        case 2: if (!r[a].True()) pc = target; break;
        case 3: r[a] = Value::Bool(x == y); break;
        case 4: r[a] = Value::Bool(x != y); break;
        case 5: r[a] = Value::Bool(x >= y); break;
        case 6: r[a] = Value::Bool(x > y); break;
        case 7: r[a] = Value::Bool(x <= y); break;
        case 8: r[a] = Value::Bool(x < y); break;
        case 9: r[a] = Value::Bool(r[b].True() || r[c].True()); break;
        case 10: r[a] = Value::Bool(r[b].True() && r[c].True()); break;
        case 11:
        case 19: r[a] = r[b]; break;
        case 12: r[a] = Number(r[b], r[c], x + y); break;
        case 13: r[a] = Number(r[b], r[c], x - y); break;
        case 14: r[a] = Number(r[b], r[c], x * y); break;
        case 15: r[a] = Number(r[b], r[c], y != 0.0 ? x / y : 0.0); break;
        case 16: r[a] = Number(r[b], r[c], std::isfinite(std::pow(x, y)) ? std::pow(x, y) : 0.0); break;
        case 17: r[a] = Number(r[b], r[c], y != 0.0 ? std::fmod(x, y) : 0.0); break;
        case 20:
        case 21:
        case 22: r[a] = Value::Int(static_cast<i32>(next())); break;
        case 23: r[a] = Value::Float(real(next())); break;
        case 24:  // out of a table, and what another program returns: nothing seen needs them
        case 27:
        case 30: r[a] = {}; break;
        case 18:
        case 28: break;
        case 25: r[a] = {}; break;
        case 29: next(); r[a] = {}; break;
        case 32: push(a, r[b]); break;
        case 33: r[a] = Call(b, c, arguments, object, sharedOnly); break;
        case 34: r[a] = Value::Bool(!r[b].True()); break;
        case 35: r[a] = {r[b].kind, -x}; break;
        case 36: {
          const u32 again = next();
          if (y < 0.0 ? r[a].number >= x : r[a].number <= x) {
            r[a] = Number(r[a], r[c], r[a].number + y);
            pc = again;
          }
          break;
        }
        case 37:
        case 39: push(a, Value::Int(static_cast<i32>(next()))); break;
        case 38: push(a, Value::Float(real(next()))); break;
        case 40: push(a, Value::Int(static_cast<i32>(b))); break;
        case 41: push(a, Value::Float(static_cast<float>(b))); break;
        case 31:
        case 42: return;
        default: break;
      }
    }
  }

private:
  Value Call(u32 function, u32 count, std::vector<ScriptCall::Argument>& arguments, u32 object, bool sharedOnly) {
    const size_t given = std::min<size_t>(count, arguments.size());
    ScriptCall call{static_cast<ScriptFunction>(function), {arguments.end() - static_cast<std::ptrdiff_t>(given), arguments.end()}};
    arguments.resize(arguments.size() - given);
    if (call.function == ScriptFunction::MultiParticle) {
      scene_.shared_[call.I(54)] = std::move(call);
      return {};
    }
    if (call.function == ScriptFunction::Collect) {
      // The pickups to be found when riding the mountain: the game takes them out of every other event
      // (cCollectPool::collectInst).
      for (u32 i = 1; i <= 20; ++i) {
        if (call.Given(i)) scene_.gone_.insert(static_cast<u32>(call.I(i)));
      }
      return {};
    }
    if (sharedOnly) return {};
    if (function == kIsGameMode) return Value::Bool(call.I(0, -1) == 0);  // a race
    if (function == kMission) return Value::Int(0);  // nobody is on one, or has done it
    if (function == kIsIconEnabled) return Value::Bool(true);
    if (function == kRandom) return Value::Float((call.F(0, 0.0f) + call.F(1, 1.0f)) * 0.5f);
    if (function == kHasActiveObject) {
      const u32 other = static_cast<u32>(call.I(0, static_cast<i32>(object)));
      return Value::Bool(scene_.calls_.contains(other));
    }

    const u32 at = ObjectArgument(call.function);
    const i32 named = call.I(at, -1);
    const u32 about = named == -1 ? object : static_cast<u32>(named);
    const auto show = [&](bool shown) { scene_.shown_[about] = shown; };
    switch (call.function) {
      case ScriptFunction::MakeObject:
        if (call.I(1) != 0) scene_.solid_[about] = true;
        if (call.I(2) != 0) show(true);
        break;
      case ScriptFunction::MakeAnimObject:
        if (call.I(9) != 0) show(true);
        break;
      case ScriptFunction::MakeDead:
      case ScriptFunction::HideInstance:
        // Kind 1 puts an object back as it started out.
        if (call.function == ScriptFunction::MakeDead && call.I(1) != 0) {
          scene_.shown_.erase(about);
          scene_.solid_.erase(about);
        } else {
          show(false);
          scene_.solid_[about] = false;
          if (call.function == ScriptFunction::HideInstance) scene_.calls_.erase(about);  // with all that was on it
        }
        break;
      case ScriptFunction::MakeFlag:
      case ScriptFunction::MakeParticle: show(false); break;  // only the cloth, or the particles, are drawn
      case ScriptFunction::AddChild:
      case ScriptFunction::AddSpline:
      case ScriptFunction::AddMultiSpline:
      case ScriptFunction::AddUVScroll:
      case ScriptFunction::AddParticle:
      case ScriptFunction::Crowd2d:
      case ScriptFunction::AddHalo:
      case ScriptFunction::MultiParticleInst: break;
      default: return {};  // sounds, rails, missions and the like
    }
    scene_.calls_[about].push_back(std::move(call));
    return {};
  }

  SceneScripts& scene_;
  const Bytes& d_;
};

void SceneScripts::Run(u32 section, std::span<const u8> file) {
  const Bytes d(file);
  if (d.U16(0) != kFormat) return;
  const size_t headers = d.U32(0x1C), scripts = d.U32(0x3C), records = d.U32(0x40), ofObjects = d.U32(0x48), offsets = d.U32(0x50);
  const u32 scriptCount = d.U32(0x38), objects = d.U32(0x44), recordCount = d.U32(0x4C);
  if (!d.Has(scripts, size_t{scriptCount} * 4) || !d.Has(ofObjects, size_t{objects} * 2)) return;
  Machine machine(*this, d);

  // Shared effects and the pickups are listed by programs of the section's own, found by what they call.
  for (u32 i = 0; i < scriptCount; ++i) {
    const size_t chunk = d.U32(scripts + size_t{i} * 4);
    const u32 code = d.U32(chunk + 4) / 4;
    for (u32 k = 4; k < code && d.Has(chunk + size_t{k} * 4, 4); ++k) {
      const u32 word = d.U32(chunk + size_t{k} * 4);
      const auto called = static_cast<ScriptFunction>((word >> 16) & 0xFF);
      if ((word & 0xFF) != 33 || (called != ScriptFunction::MultiParticle && called != ScriptFunction::Collect)) continue;
      machine.Run(chunk, 0, true);
      break;
    }
  }

  for (const size_t stage : {size_t{0}, size_t{1}}) {  // when it is loaded, then when a rider comes near
    for (u32 i = 0; i < objects; ++i) {
      const u32 record = d.U16(ofObjects + size_t{i} * 2);
      if (record >= recordCount) continue;
      const size_t at = records + d.U32(offsets + size_t{record} * 4);
      if (!d.Has(at, 12)) continue;
      const u32 object = i << 8 | section;
      if (stage == 0) records_[object] = file.subspan(at);
      if (stage == 0 && ((d.U32(at + 4) >> 16) & 1) == 0) startsShown_[object] = false;
      const u32 own = d.U32(at + 8);
      if (own == kNone) continue;
      const size_t header = headers + size_t{own >> 8} * 24;
      const u32 program = d.Has(header, 24) ? d.U32(header + stage * 4) : kNone;
      if (program == kNone || (program >> 8) >= scriptCount) continue;
      machine.Run(d.U32(scripts + size_t{program >> 8} * 4), object, false);
    }
  }

  // The mountain's challenges, each with a program for whenever something about them changes, which puts their own gates
  // and banners out or away. They are run as each event begins (cWScriptMan::updateWorld).
  const size_t splines = d.U32(0x58);
  for (u32 i = 0; i < d.U32(0x54) && d.Has(splines + size_t{i} * 4, 4); ++i) {
    splines_[i << 8 | section] = {static_cast<u16>(d.I16(splines + size_t{i} * 4)), static_cast<u16>(d.I16(splines + size_t{i} * 4 + 2))};
  }

  const size_t missions = d.U32(0x24);
  const u32 missionCount = d.U32(0x20);
  for (u32 i = 0; i < missionCount && d.Has(missions + size_t{i} * 84, 84); ++i) {
    const u32 program = d.U32(missions + size_t{i} * 84 + 76);
    if (program != kNone && (program >> 8) < scriptCount) machine.Run(d.U32(scripts + size_t{program >> 8} * 4), kNone, false);
  }
}

SceneScripts::Spline SceneScripts::OfSpline(u32 path) const {
  const auto it = splines_.find(path);
  return it == splines_.end() ? Spline{} : it->second;
}

const std::vector<ScriptCall>& SceneScripts::For(u32 object) const {
  static const std::vector<ScriptCall> kNothing;
  const auto found = calls_.find(object);
  return found != calls_.end() && !gone_.contains(object) ? found->second : kNothing;
}

std::span<const u8> SceneScripts::CollisionRecord(u32 object) const {
  const auto found = records_.find(object);
  return found != records_.end() ? found->second : std::span<const u8>{};
}

bool SceneScripts::Solid(u32 object) const {
  if (gone_.contains(object)) return false;
  if (const auto changed = solid_.find(object); changed != solid_.end()) return changed->second;
  return ((Bytes(CollisionRecord(object)).U32(4) >> 16) & 0x20) != 0;
}

bool SceneScripts::Shown(u32 object) const {
  if (gone_.contains(object)) return false;
  if (const auto changed = shown_.find(object); changed != shown_.end()) return changed->second;
  const auto start = startsShown_.find(object);
  return start == startsShown_.end() || start->second;
}

}  // namespace ssx::online::ssx3
