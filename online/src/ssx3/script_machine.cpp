#include "script_machine.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::online::ssx3 {
namespace {

// Far more than any of the game's programs takes to run once; a damaged one may never end.
constexpr u32 kMaxSteps = 20000;

ScriptValue Number(const ScriptValue& a, const ScriptValue& b, double result) {
  const bool whole = a.kind == ScriptValue::Kind::Int && b.kind == ScriptValue::Kind::Int;
  return whole ? ScriptValue::Int(ScriptInt(result)) : ScriptValue::Float(static_cast<float>(result));
}

float Real(u32 bits) {
  float v;
  std::memcpy(&v, &bits, sizeof(v));
  return std::isfinite(v) ? v : 0.0f;
}

}  // namespace

i32 ScriptInt(double v) {
  if (!(v > -2147483648.0)) return INT32_MIN;
  return v < 2147483647.0 ? static_cast<i32>(v) : INT32_MAX;
}

void RunScript(const Bytes& d, size_t chunk, const ScriptCalls& call) {
  if (!d.Has(chunk, 16)) return;
  const size_t functions = chunk + d.U32(chunk + 4), code = chunk + 16;
  if (functions < code || !d.Has(functions, 16)) return;
  const u32 count = static_cast<u32>((functions - code) / 4);
  u32 pc = d.U32(functions + 4);
  std::array<ScriptValue, 256> r;
  std::vector<ScriptArgument> arguments;
  const auto push = [&](u32 index, const ScriptValue& v) {
    if (arguments.size() < 1024) arguments.push_back({index, v});
  };
  const auto next = [&] { return pc < count ? d.U32(code + size_t{pc++} * 4) : 0u; };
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
      case 3: r[a] = ScriptValue::Bool(x == y); break;
      case 4: r[a] = ScriptValue::Bool(x != y); break;
      case 5: r[a] = ScriptValue::Bool(x >= y); break;
      case 6: r[a] = ScriptValue::Bool(x > y); break;
      case 7: r[a] = ScriptValue::Bool(x <= y); break;
      case 8: r[a] = ScriptValue::Bool(x < y); break;
      case 9: r[a] = ScriptValue::Bool(r[b].True() || r[c].True()); break;
      case 10: r[a] = ScriptValue::Bool(r[b].True() && r[c].True()); break;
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
      case 22: r[a] = ScriptValue::Int(static_cast<i32>(next())); break;
      case 23: r[a] = ScriptValue::Float(real(next())); break;
      case 24:  // out of a table, and what another program returns: nothing seen needs them
      case 27:
      case 30: r[a] = {}; break;
      case 18:
      case 28: break;
      case 25: r[a] = {}; break;
      case 29: next(); r[a] = {}; break;
      case 32: push(a, r[b]); break;
      case 33: {
        const size_t given = std::min<size_t>(c, arguments.size());
        r[a] = call(b, std::span(arguments).last(given));
        arguments.resize(arguments.size() - given);
        break;
      }
      case 34: r[a] = ScriptValue::Bool(!r[b].True()); break;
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
      case 39: push(a, ScriptValue::Int(static_cast<i32>(next()))); break;
      case 38: push(a, ScriptValue::Float(real(next()))); break;
      case 40: push(a, ScriptValue::Int(static_cast<i32>(b))); break;
      case 41: push(a, ScriptValue::Float(static_cast<float>(b))); break;
      case 31:
      case 42: return;
      default: break;
    }
  }
}

void ScanScript(const Bytes& d, size_t chunk, const ScriptCalls& call) {
  if (!d.Has(chunk, 16)) return;
  const size_t functions = chunk + d.U32(chunk + 4), code = chunk + 16;
  if (functions < code || !d.Has(functions, 16)) return;
  const u32 count = static_cast<u32>((functions - code) / 4);
  std::array<ScriptValue, 256> r;  // what was last written to each, going straight down
  std::vector<ScriptArgument> arguments;
  for (u32 pc = 0; pc < count;) {
    const auto next = [&] { return pc < count ? d.U32(code + size_t{pc++} * 4) : 0u; };
    const u32 word = next(), op = word & 0xFF, a = (word >> 8) & 0xFF, b = (word >> 16) & 0xFF, c = word >> 24;
    const auto push = [&](const ScriptValue& v) {
      if (arguments.size() < 1024) arguments.push_back({a, v});
    };
    switch (op) {
      case 20: case 21: case 22: r[a] = ScriptValue::Int(static_cast<i32>(next())); break;
      case 23: r[a] = ScriptValue::Float(Real(next())); break;
      case 11: case 19: r[a] = r[b]; break;
      case 29: case 36: next(); r[a] = {}; break;
      case 32: push(r[b]); break;
      case 37: case 39: push(ScriptValue::Int(static_cast<i32>(next()))); break;
      case 38: push(ScriptValue::Float(Real(next()))); break;
      case 40: push(ScriptValue::Int(static_cast<i32>(b))); break;
      case 41: push(ScriptValue::Float(static_cast<float>(b))); break;
      case 33: {
        const size_t given = std::min<size_t>(c, arguments.size());
        call(b, std::span(arguments).last(given));
        arguments.resize(arguments.size() - given);
        r[a] = {};
        break;
      }
      case 0: case 1: case 2: case 18: case 28: case 31: case 42: break;
      default: r[a] = {}; break;
    }
  }
}

}  // namespace ssx::online::ssx3
