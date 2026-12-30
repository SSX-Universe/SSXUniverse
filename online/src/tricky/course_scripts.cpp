#include "course_scripts.h"

#include "bx/bxobjnode.h"
#include "object/railmannode.h"
#include "object/scriptnode.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace ssx::online::tricky {
namespace {

constexpr int kDeepest = 8;  // scripts that run scripts

bool SameName(std::string_view a, const char (&name)[0x10]) {
  const std::string_view b(name, strnlen(name, sizeof(name)));
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) { return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y)); });
}

}  // namespace

// Nothing here has been checked before: a script is looked at only as far as the file goes.
template <class T>
const T* CourseScripts::At(const void* place, size_t more) const {
  const uintptr_t first = reinterpret_cast<uintptr_t>(file_.data()), at = reinterpret_cast<uintptr_t>(place);
  if (at < first || at % 4 != 0 || at - first > file_.size() || file_.size() - (at - first) < sizeof(T) + more) return nullptr;
  return static_cast<const T*>(place);
}

template <class Each>
void CourseScripts::Commands(const game::tScriptData& script, const Each& each) const {
  const char* at = script.Commands;
  for (int i = 0; i < script.NumCommands; ++i) {
    const auto* command = At<game::tScriptCommand>(at);
    if (!command || command->Size < static_cast<int>(sizeof(game::tScriptCommand)) || !At<char[1]>(at, static_cast<size_t>(command->Size) - 1)) return;
    if (!each(*command)) return;
    at += command->Size;
  }
}

namespace {

// A command as what its kind has, or null if it is too short for that.
template <class T>
const T* As(const game::tScriptCommand& command) {
  return command.Size >= static_cast<int>(sizeof(T)) ? reinterpret_cast<const T*>(&command) : nullptr;
}
struct OneNumber : game::tScriptCommand {
  int a;
};
struct TwoNumbers : OneNumber {
  int b;
};

}  // namespace

CourseScripts::CourseScripts(const game::cCourseData& course, std::span<const char> file, bool points, std::string_view start, const std::function<bool(int)>& without)
    : scripts_(*course.Scripts), file_(file), things_(static_cast<size_t>(course.Resolver.RefMan.Header->NumInstances)), rows_(things_.size()),
      railsOff_(static_cast<size_t>(course.Resolver.RefMan.Header->NumSplines)), railSwitches_(railsOff_.size()) {
  for (size_t i = 0; i < things_.size(); ++i) {
    if (without && without(static_cast<int>(i))) {
      things_[i].gone = true;
      continue;
    }
    const game::tInstanceRecord& thing = course.Resolver.RefMan.Header->Instances[static_cast<int>(i)];
    const int row = thing.Scripts->Index;
    if (row < 0) continue;
    const auto* own = At<game::tInstanceScriptRow>(static_cast<const game::tInstanceScriptRow*>(scripts_.Indices) + row);
    rows_[i] = own;
    if (!own) continue;
    const int focus = own->Scripts[game::kInstanceScript_OnFocus];
    if (DoesSomethingOnce(focus)) whenNear_.push_back(static_cast<int>(i));
    else RunNumber(focus, static_cast<int>(i), 0);
  }
  RunNamed(!start.empty() ? start : points ? "ShowoffMode" : "RaceMode");  // cAI::startModeScripts
  FindChanges(points);
  const auto effects = [&](const game::tScriptData& script) {
    Commands(script, [&](const game::tScriptCommand& command) {
      const auto* made = command.Type == game::kScript_MakeEffect || command.Type == game::kScript_MakeNode ? As<game::tMakeParticleData>(command) : nullptr;
      const bool particles = made && (command.Type == game::kScript_MakeEffect ? made->Kind == game::kScriptEffect_Emitter || made->Kind == game::kScriptEffect_CollideEmitter
                                                                               : made->Kind == game::ATYPE_PARTICLE);
      if (particles) effects_.insert(made->TextureId);
      return true;
    });
  };
  for (int i = 0; i < scripts_.NumScripts; ++i) effects(scripts_.Scripts[i]);
  for (int i = 0; i < scripts_.NumNamedScripts; ++i) effects(scripts_.NamedScripts[i].Script);
}

bool CourseScripts::DoesSomethingOnce(int script) const {
  if (script < 0 || script >= scripts_.NumScripts) return false;
  bool once = false;
  Commands(scripts_.Scripts[script], [&](const game::tScriptCommand& command) {
    const auto* one = As<OneNumber>(command);
    // One that goes round for good is on its way before anybody comes near: it is seen from further off than in the game.
    const auto* along = As<game::tSplinePathData>(command);
    const bool goesRound = along && (along->EndMode == game::kSplinePathEnd_Restart || along->EndMode == game::kSplinePathEnd_TurnBack);
    const auto* debounce = As<game::tMakeDebounceData>(command);  // one that nothing ends keeps such a thing there
    const bool stays = debounce && debounce->Time < 0.0f;
    const bool lasts = one && (command.Type == game::kScript_MakeNode ? one->a != game::ATYPE_DEAD && (one->a != game::ATYPE_DEBOUNCE || stays)
                                                                      : command.Type == game::kScript_MakeEffect && (one->a != game::kScriptEffect_SplinePath || goesRound));
    once = once || !lasts;
    return true;
  });
  return once;
}

// A script by its number is one that runs on a thing, by its name one of the course's (cScriptNode's constructors).
void CourseScripts::RunNumber(int script, int instance, int deep) {
  if (script < 0 || script >= scripts_.NumScripts || instance < 0 || static_cast<size_t>(instance) >= things_.size()) return;
  Run(scripts_.Scripts[script], instance, deep);
}

void CourseScripts::RunNamed(int script, int deep) {
  if (script >= 0 && script < scripts_.NumNamedScripts) Run(scripts_.NamedScripts[script].Script, -1, deep);
}

void CourseScripts::RunNamed(std::string_view name) {
  for (int i = 0; i < scripts_.NumNamedScripts; ++i) {
    if (SameName(name, scripts_.NamedScripts[i].Name)) return RunNamed(i, 0);
  }
}

// cScriptNode::runCommand and makeNode.
void CourseScripts::Run(const game::tScriptData& script, int instance, int deep) {
  if (deep > kDeepest) return;
  Commands(script, [&](const game::tScriptCommand& command) {
    const auto* one = As<OneNumber>(command);
    const auto* two = As<TwoNumbers>(command);
    switch (command.Type) {
      case game::kScript_Check:
        return one && one->a == game::kScriptCheck_HasNoNode;  // the others ask about a rider, or chance
      case game::kScript_RunScriptOnOther:
        if (two) RunNumber(two->b, two->a, deep + 1);
        break;
      case game::kScript_RunScript:
      case game::kScript_RunScriptAlone:
        if (one) RunNamed(one->a, deep + 1);
        break;
      case game::kScript_AddRail:
        if (two && two->a >= 0 && static_cast<size_t>(two->a) < railsOff_.size()) railsOff_[static_cast<size_t>(two->a)] = two->b == 0;
        break;
      case game::kScript_MakeNode: {
        if (instance < 0 || !one) break;
        Thing& thing = things_[static_cast<size_t>(instance)];
        if (one->a == game::ATYPE_DEAD) {
          const auto* dead = As<game::tMakeDeadData>(command);
          if (dead && dead->Type >= game::kMakeDead_Dead) thing.gone = true;
        } else if (one->a == game::ATYPE_ANIMOBJECT) {
          thing.animates = As<game::tAnimObjectData>(command);
        } else if (one->a == game::ATYPE_UVSCROLL) {
          thing.scrolls = As<game::tMakeUVScrollData>(command);
        } else if (one->a == game::ATYPE_TEXFLIP) {
          thing.flips = As<game::tMakeTexFlipData>(command);
        } else if (one->a == game::ATYPE_UVSCROLLTEXFLIP) {
          thing.both = As<game::tMakeUVScrollTexFlipData>(command);
        } else if (one->a == game::ATYPE_CROWDBOX) {
          thing.crowd = As<game::tMakeCrowdBoxData>(command);
        } else if (one->a == game::ATYPE_MOVIE) {
          thing.film = true;
        } else if (one->a == game::ATYPE_FLAG) {
          thing.waves = As<game::tMakeFlagData>(command);
        }
        break;
      }
      default: break;
    }
    return true;
  });
}

// Everything that can still happen: whatever is touched, breaks or runs out, the countdown, and what a script does after a
// wait. Of an instance's own scripts the first runs at once, as the race begins, unless it waits for somebody (WhenNear).
void CourseScripts::FindChanges(bool points) {
  for (size_t i = 0; i < things_.size(); ++i) {
    const auto* own = rows_[i];
    if (!own) continue;
    for (int k = 0; k < static_cast<int>(std::size(own->Scripts)); ++k) {
      const int script = own->Scripts[k];
      if (script < 0 || script >= scripts_.NumScripts) continue;
      if (k == game::kInstanceScript_OnCollide) things_[i].hit = true;
      Follow(scripts_.Scripts[script], static_cast<int>(i), k != game::kInstanceScript_OnFocus || DoesSomethingOnce(script));
    }
  }
  // The names the game itself knows (ai/ai.cpp); the others are run by these.
  for (const std::string_view name : {std::string_view("NoCountdown"), std::string_view("StartCountdown"), std::string_view("EndCountdown"), std::string_view(points ? "ShowoffMode" : "RaceMode")}) {
    for (int i = 0; i < scripts_.NumNamedScripts; ++i) {
      if (SameName(name, scripts_.NamedScripts[i].Name)) Follow(scripts_.NamedScripts[i].Script, -1, true);
    }
  }
}

void CourseScripts::Switches(int rail) {
  if (rail >= 0 && static_cast<size_t>(rail) < railSwitches_.size()) railSwitches_[static_cast<size_t>(rail)] = true;
}

void CourseScripts::Follow(const game::tScriptData& first, int on, bool isLater) {
  struct Next {
    const game::tScriptData* script;
    int instance;
    bool later;
  };
  std::vector<Next> next{{&first, on, isLater}};
  while (!next.empty()) {
    Next now = next.back();
    next.pop_back();
    if (!followed_.insert({now.script, now.instance, now.later}).second) continue;
    Commands(*now.script, [&](const game::tScriptCommand& command) {
      const auto* one = As<OneNumber>(command);
      const auto* two = As<TwoNumbers>(command);
      if (command.Type == game::kScript_Wait) now.later = true;
      if (command.Type == game::kScript_RunScriptOnOther && two && two->a >= 0 && static_cast<size_t>(two->a) < things_.size() && two->b >= 0 && two->b < scripts_.NumScripts) {
        next.push_back({&scripts_.Scripts[two->b], two->a, now.later});
      } else if ((command.Type == game::kScript_RunScript || command.Type == game::kScript_RunScriptAlone) && one && one->a >= 0 && one->a < scripts_.NumNamedScripts) {
        next.push_back({&scripts_.NamedScripts[one->a].Script, -1, now.later});
      } else if (command.Type == game::kScript_AddRail && two) {
        if (now.later) Switches(two->a);
      } else if (command.Type == game::kScript_MakeEffect && one && one->a == game::kScriptEffect_SplinePath && now.instance >= 0) {
        things_[static_cast<size_t>(now.instance)].changes = things_[static_cast<size_t>(now.instance)].along = true;
        const auto* along = As<game::tSplinePathData>(command);
        if (along && along->ShowPath != 0) wires_.try_emplace(along->Path, std::array<float, 3>{along->PathRed, along->PathGreen, along->PathBlue});
      } else if (command.Type == game::kScript_MakeNode && one && now.instance >= 0) {
        Thing& thing = things_[static_cast<size_t>(now.instance)];
        const auto* dead = As<game::tMakeDeadData>(command);
        switch (one->a) {
          case game::ATYPE_ANIMDELTA:  // these wait for a signal
          case game::ATYPE_ANIMCOMBO: thing.changes = true; break;
          case game::ATYPE_DEAD: thing.changes = thing.changes || (now.later && dead && dead->Type >= game::kMakeDead_Dead); break;
          case game::ATYPE_ROLLER: case game::ATYPE_ANIMOBJECT: case game::ATYPE_ANIMTEXFLIP: case game::ATYPE_MESHANIM: case game::ATYPE_TEXFLIP: case game::ATYPE_CRACKED: case game::ATYPE_FENCE: thing.changes = thing.changes || now.later; break;
          // What only looks different is worked out from the time alone, unless it begins or ends at some moment.
          case game::ATYPE_UVSCROLL: case game::ATYPE_UVSCROLLTEXFLIP: {
            const auto* scroll = As<game::tMakeUVScrollData>(command);
            thing.changes = thing.changes || now.later || (scroll && scroll->Life > 0.0f);
            break;
          }
          case game::ATYPE_FLAG: {
            const auto* flag = As<game::tMakeFlagData>(command);
            const bool some = now.later || (flag && flag->Time > 0.0f);
            thing.changes = thing.changes || some, thing.bends = thing.bends || some, thing.flat = true;
            break;
          }
          case game::ATYPE_BOOST: case game::ATYPE_RANDOMBOOST: case game::ATYPE_ZBOOST: thing.pushes = true; break;
          case game::ATYPE_CROWDBOX: thing.changes = thing.changes || now.later, thing.cheers = true; break;
          case game::ATYPE_MOVIE: thing.changes = thing.changes || now.later, thing.films = true; break;
          case game::ATYPE_RAIL:
            thing.changes = true;  // nothing draws it meanwhile
            if (two) Switches(two->b & 0xFFFF);
            break;
          default: break;
        }
        if (one->a == game::ATYPE_FENCE) thing.bends = true;
      }
      return true;
    });
  }
}

}  // namespace ssx::online::tricky
