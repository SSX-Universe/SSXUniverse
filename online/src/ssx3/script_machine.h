#pragma once

// Runs SSX 3's small compiled programs, which are part of its courses. The files are the player's own and may be damaged:
// anything outside them reads as nothing, and a program that never ends is stopped.
//
// Ported from the SSX 3 decomp: luno/lunovm.cpp and lunovar.cpp
#include "bytes.h"

#include <functional>
#include <span>
#include <vector>

namespace ssx::online::ssx3 {

struct ScriptValue {
  enum class Kind : u8 { Nil, Int, Float };
  Kind kind = Kind::Nil;
  double number = 0.0;

  static ScriptValue Int(i32 v) { return {Kind::Int, static_cast<double>(v)}; }
  static ScriptValue Float(float v) { return {Kind::Float, static_cast<double>(v)}; }
  static ScriptValue Bool(bool v) { return Int(v ? 1 : 0); }
  bool True() const { return kind != Kind::Nil && number != 0.0; }
};

i32 ScriptInt(double v);

struct ScriptArgument {
  u32 index = 0;  // which of the function's parameters
  ScriptValue value;
};

// Called for each of the game's functions, by its number, with the arguments that were given.
using ScriptCalls = std::function<ScriptValue(u32 function, std::span<const ScriptArgument> arguments)>;

// Runs the program at `chunk` of a section's script file.
void RunScript(const Bytes& file, size_t chunk, const ScriptCalls& call);

// Every call a program could make, whichever way it goes, with those arguments that are written down in it; the others
// are Nil.
void ScanScript(const Bytes& file, size_t chunk, const ScriptCalls& call);

}  // namespace ssx::online::ssx3
