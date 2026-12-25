#include "course_scripts.h"

#include "bx/bxobjnode.h"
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

CourseScripts::CourseScripts(const game::cCourseData& course, std::span<const char> file, bool points)
    : scripts_(*course.Scripts), file_(file), things_(static_cast<size_t>(course.Resolver.RefMan.Header->NumInstances)),
      railsOff_(static_cast<size_t>(course.Resolver.RefMan.Header->NumSplines)) {
  for (size_t i = 0; i < things_.size(); ++i) {
    const game::tInstanceRecord& thing = course.Resolver.RefMan.Header->Instances[static_cast<int>(i)];
    const int row = thing.Scripts->Index;
    if (row < 0) continue;
    const auto* own = At<game::tInstanceScriptRow>(static_cast<const game::tInstanceScriptRow*>(scripts_.Indices) + row);
    if (own) RunNumber(own->Scripts[game::kInstanceScript_OnFocus], static_cast<int>(i), 0);
  }
  RunNamed(points ? "ShowoffMode" : "RaceMode");  // cAI::startModeScripts
  OpenWays();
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
        }
        break;
      }
      default: break;
    }
    return true;
  });
}

// What one thing's script animates another with. Elysium's doors stand across the only way down until riders come near.
void CourseScripts::OpenWays() {
  for (int i = 0; i < scripts_.NumScripts; ++i) {
    Commands(scripts_.Scripts[i], [&](const game::tScriptCommand& command) {
      const auto* run = As<TwoNumbers>(command);
      if (command.Type != game::kScript_RunScriptOnOther || !run || run->a < 0 || static_cast<size_t>(run->a) >= things_.size() || run->b < 0 || run->b >= scripts_.NumScripts) return true;
      Thing& thing = things_[static_cast<size_t>(run->a)];
      if (thing.animates) return true;
      Commands(scripts_.Scripts[run->b], [&](const game::tScriptCommand& other) {
        const auto* data = As<game::tAnimObjectData>(other);
        if (other.Type != game::kScript_MakeNode || !data || data->Kind != game::ATYPE_ANIMOBJECT) return true;
        thing.animates = data;
        thing.ended = data->Type == game::kAnimObject_Once;
        return false;
      });
      return true;
    });
  }
}

}  // namespace ssx::online::tricky
