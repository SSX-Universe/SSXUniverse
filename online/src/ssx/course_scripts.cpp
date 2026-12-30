#include "course_scripts.h"

#include "object/animobject.h"
#include "object/scriptnode.h"
#include "object/splinepathnode.h"

#include <algorithm>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

// Nothing here has been checked before: a script is looked at only as far as the file goes.
template <class Each>
void Commands(const CourseFiles& files, int script, const Each& each) {
  const game::tScriptData* data = game::getWScriptScript(&files.data, script);
  if (!data) return;
  const uintptr_t first = reinterpret_cast<uintptr_t>(static_cast<const void*>(files.data.Scripts)), end = first + files.ScriptBytes();
  uintptr_t at = reinterpret_cast<uintptr_t>(static_cast<const char*>(data->Commands));
  for (int i = 0; i < data->NumCommands; ++i) {
    if (at < first || at % 4 != 0 || at > end || end - at < sizeof(game::tScriptCommand)) return;
    const auto& command = *reinterpret_cast<const game::tScriptArgCommand*>(at);
    if (command.Size < sizeof(game::tScriptCommand) || command.Size > end - at) return;
    each(command);
    at += command.Size;
  }
}

// A command as what its kind has, or null if it is too short for that.
template <class T>
const T* As(const game::tScriptCommand& command) {
  return command.Size >= sizeof(T) ? reinterpret_cast<const T*>(&command) : nullptr;
}

bool HasNumbers(const game::tScriptArgCommand& command, size_t many) { return command.Size >= sizeof(game::tScriptCommand) + many * 4; }

int NumberOf(const CourseFiles& files, int section, int index) {
  if (section < 0 || section > 0xFFFF || index < 0 || index > 0xFFFF) return -1;
  game::tInstanceId id{};
  id.Section = static_cast<unsigned short>(section), id.Index = static_cast<unsigned short>(index);
  return files.ThingAt(id);
}

}  // namespace

CourseScripts::CourseScripts(const CourseFiles& files) : things_(files.things.size()) {
  if (!files.data.Scripts) return;
  const int count = files.data.Scripts->NumScripts;
  // What each script makes of what it runs on, and whether that only goes on from then or happens once.
  std::vector<Thing> does(static_cast<size_t>(std::max(count, 0)));
  std::vector<bool> once(does.size());
  std::vector<std::pair<int, int>> onOthers;  // which script runs on which thing
  for (int s = 0; s < count; ++s) {
    Thing& thing = does[static_cast<size_t>(s)];
    Commands(files, s, [&](const game::tScriptArgCommand& command) {
      const int first = HasNumbers(command, 1) ? command.Args[0].Integer : -1;
      const game::tMakeParticleData* particles = nullptr;
      bool lasts = command.Type == game::kScript_Signal || command.Type == game::kScript_SignalUnchecked;
      if (command.Type == game::kScript_MakeNode) {
        // One that nothing ends keeps what goes along a way there.
        const auto* debounce = first == game::ATYPE_DEBOUNCE ? As<game::tMakeDebounceData>(command) : nullptr;
        lasts = first == game::ATYPE_DEBOUNCE ? debounce && debounce->Time < 0.0f : first != game::ATYPE_DEAD;
        switch (first) {
          case game::ATYPE_ANIMTEXFLIP: case game::ATYPE_TEXFLIP: case game::ATYPE_UVSCROLLTEXFLIP: thing.flips = thing.changes = true, thing.animates |= first == game::ATYPE_ANIMTEXFLIP, thing.slides |= first == game::ATYPE_UVSCROLLTEXFLIP; break;
          case game::ATYPE_BOOST: case game::ATYPE_RANDOMBOOST: case game::ATYPE_ZBOOST: thing.pushes = true; break;
          case game::ATYPE_FENCE: case game::ATYPE_FLAG: thing.bends = thing.changes = true; break;
          case game::ATYPE_CROWDBOX: thing.cheers = thing.changes = true; break;
          case game::ATYPE_ANIMOBJECT: case game::ATYPE_ANIMDELTA: case game::ATYPE_ANIMCOMBO: thing.animates = thing.changes = true; break;
          case game::ATYPE_ROLLER: case game::ATYPE_DEAD: case game::ATYPE_CRACKED:
          case game::ATYPE_MESHANIM: thing.changes = true; break;
          case game::ATYPE_UVSCROLL: thing.slides = thing.changes = true; break;
          case game::ATYPE_RAIL:
            if (const auto* rail = As<game::tMakeRailData>(command)) switched_.insert(rail->Rail.Index);
            break;
          case game::ATYPE_PARTICLE: particles = As<game::tMakeParticleData>(command); break;
          default: break;
        }
      } else if (command.Type == game::kScript_MakeEffect) {
        if (first == game::kScriptEffect_Emitter) {
          particles = As<game::tMakeParticleData>(command);
          lasts = particles && particles->Duration < 0.0f;
        } else if (first == game::kScriptEffect_SplinePath) {
          thing.along = thing.changes = true;
          const auto* along = As<game::tSplinePathData>(command);
          // One that goes round for good is on its way before anybody comes near: it is seen from further off than in the game.
          lasts = along && (along->EndMode == game::kSplinePathEnd_Restart || along->EndMode == game::kSplinePathEnd_TurnBack);
          if (along && along->ShowPath != 0) wires_.try_emplace(along->Path.Index, std::array<float, 3>{along->PathRed, along->PathGreen, along->PathBlue});
        } else if (first == game::kScriptEffect_CrowdBox) {
          lasts = true;
          if (const auto* people = As<game::tMakeCrowdBoxData>(command)) {
            for (const game::tInstanceId& id : people->Frames) {
              if (const int frame = files.ThingAt(id); frame >= 0) people_.insert(frame);
            }
          }
        }
      } else if (command.Type == game::kScript_RunScriptOnOther && HasNumbers(command, 3)) {
        const int other = NumberOf(files, command.Args[0].Integer, command.Args[1].Integer), script = command.Args[2].Integer;
        if (other >= 0 && script >= 0 && script < count) onOthers.emplace_back(script, other);
      }
      if (particles) effects_.insert(particles->TextureId);
      if (!lasts) once[static_cast<size_t>(s)] = true;
    });
  }
  const auto add = [&](size_t thing, int script) {
    const Thing& from = does[static_cast<size_t>(script)];
    Thing& to = things_[thing];
    to.changes |= from.changes, to.flips |= from.flips, to.bends |= from.bends, to.cheers |= from.cheers, to.along |= from.along, to.animates |= from.animates, to.slides |= from.slides, to.pushes |= from.pushes;
  };
  for (size_t i = 0; i < things_.size(); ++i) {
    for (int kind = game::kInstanceScript_OnGainFocus; kind <= game::kInstanceScript_OnTrigger; ++kind) {
      const int script = game::getWScriptHeaderId(&files.data, files.things[i], kind);
      if (script < 0 || script >= count) continue;
      add(i, script);
      if (kind == game::kInstanceScript_OnCollide) things_[i].hit = true;
      if (kind == game::kInstanceScript_OnGainFocus && once[static_cast<size_t>(script)]) whenNear_.push_back(static_cast<int>(i));
    }
  }
  for (const auto& [script, thing] : onOthers) add(static_cast<size_t>(thing), script);
  // cUVScrollNode::render writes how far the textures have slid into the model, which all of its things are drawn from.
  std::set<const game::tMdrModelFile*> sliding;
  for (size_t i = 0; i < things_.size(); ++i) {
    if (things_[i].slides) sliding.insert(&files.ModelOf(*files.things[i]));
  }
  for (size_t i = 0; i < things_.size(); ++i) {
    if (sliding.contains(&files.ModelOf(*files.things[i]))) things_[i].slides = things_[i].changes = true;
  }
}

}  // namespace ssx::online::ssx1
