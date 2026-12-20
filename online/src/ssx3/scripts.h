#pragma once

// What a course's scripts do to its objects as a race begins. SSX 3's courses are brought to life by small compiled
// programs: an object can have one that runs when the course is loaded and one for when a rider comes near, and those
// hide it, start its animation, slide its textures, hang lights on it and so on. They are run once here, as if riders
// were near everything, and what they ask for is noted down for the reader to turn into the online engine's types.
//
// Ported from the SSX 3 decomp:
//   luno/lunovm.cpp, lunovar.cpp (the machine), wscript/wscriptcache.cpp (the file), wscript/wscriptfunc.cpp and
//   wscriptargs.h (the functions and what their arguments mean)
#include "bytes.h"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ssx::online::ssx3 {

// The functions whose work shows, by the game's own numbers.
enum class ScriptFunction : u8 {
  MakeObject = 0,
  MakeDead = 2,
  MakeAnimObject = 3,
  MakeFlag = 12,
  MakeParticle = 16,
  AddChild = 18,
  AddSpline = 19,
  AddMultiSpline = 20,
  AddUVScroll = 21,
  Collect = 38,
  AddParticle = 25,
  HideInstance = 29,
  Crowd2d = 88,
  AddHalo = 97,
  MultiParticle = 105,
  MultiParticleInst = 106,
};

// One call, with the arguments that were given; the others have the game's defaults.
struct ScriptCall {
  struct Argument {
    u32 index = 0;  // which of the function's parameters
    double value = 0.0;
  };
  ScriptFunction function{};
  std::vector<Argument> arguments;

  float F(u32 index, float standard = 0.0f) const;
  i32 I(u32 index, i32 standard = 0) const;
  bool Given(u32 index) const;
};

class SceneScripts {
public:
  // Reads a section's script file and runs its objects' programs. A damaged file gives fewer calls.
  void Run(u32 section, std::span<const u8> file);

  // What was asked of an object (a resource id, its section in the low byte), in order.
  const std::vector<ScriptCall>& For(u32 object) const;
  // Whether an object is there to be seen: the file says how it starts out, and the scripts may change that.
  bool Shown(u32 object) const;
  // Whether it is not part of a race at all.
  bool Gone(u32 object) const { return gone_.contains(object); }
  // Whether it can be bumped into or ridden on, seen or not.
  bool Solid(u32 object) const;
  // The file's collision record of an object, to its end: the way it is tested, some flags, its scripts, its shapes'
  // resource id, and then 12 bytes for each of its model's meshes. Empty if it has none. Valid as long as the file is.
  std::span<const u8> CollisionRecord(u32 object) const;
  // What the file says about a path: what it can be used for, and what it is made of.
  struct Spline {
    u32 flags = 0, surface = 0;
  };
  Spline OfSpline(u32 path) const;
  // The effects that several objects share, by their number.
  const std::unordered_map<i32, ScriptCall>& SharedParticles() const { return shared_; }

private:
  class Machine;

  std::unordered_map<u32, std::vector<ScriptCall>> calls_;
  std::unordered_map<u32, bool> startsShown_;
  std::unordered_map<u32, std::span<const u8>> records_;
  std::unordered_map<u32, bool> solid_;  // where the scripts changed it
  std::unordered_map<u32, bool> shown_;  // where the scripts changed it
  std::unordered_map<u32, Spline> splines_;
  std::unordered_map<i32, ScriptCall> shared_;
  std::unordered_set<u32> gone_;  // not part of a race at all
};

}  // namespace ssx::online::ssx3
