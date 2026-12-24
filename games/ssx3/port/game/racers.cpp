// How good the computer riders are (Settings > Games > SSX 3 > Event), for ps2/riders.h.
#include "common.h"
#include "ai/ai.h"
#include "ai/computer.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "ps2/riders.h"
#include "replay/replay.h"

#include "port_game.h"

namespace {

// cRiderState::PortAbility: the level, marked, as replays saved before it existed have anything there.
constexpr int kAbilityMark = 0x41420000;

struct Skill {
    int level = -1; // eBEDifficultyLevel, or -1 for the game's own
    bool expert = false;
    bool wait = true;
    bool operator!=(const Skill& o) const { return level != o.level || expert != o.expert || wait != o.wait; }
};
Skill g_used; // as the riders were last given it

Skill wanted_skill()
{
    Skill s;
    s.expert = port::option_is("racer_difficulty", "expert");
    s.level = port::option_is("racer_difficulty", "easy")     ? 0
              : port::option_is("racer_difficulty", "medium") ? 1
              : port::option_is("racer_difficulty", "hard") || s.expert ? 2
                                                                        : -1;
    s.wait = port::option_on("racers_wait", true);
    return s;
}

} // namespace

int port_racer_level(int own)
{
    const int level = wanted_skill().level;
    return level < 0 ? own : level;
}

bool port_racer_expert()
{
    return wanted_skill().expert;
}

int port_racer_glue(int own)
{
    return wanted_skill().wait ? own : own & ~AI_GLUE_SLOWDOWN;
}

void port_racer_ability_from_replay(cRider* rider)
{
    const int ability = rider->PortAbility;
    rider->mForcedAttribLevel = (ability & ~0xFF) == kAbilityMark ? ability & 0xFF : 0;
}

// After every update of a race. A replay brings its own of all this (cComputer::readFromReplayFrame).
void port_update_racers(cAI* ai)
{
    if (!ai || SSXApp->getGame()->getReplay()->isPlayback()) return;
    const Skill skill = wanted_skill();
    const bool changed = skill != g_used;
    g_used = skill;
    const int ability = port::option_int("racer_ability", 0); // "original" is 0
    for (int i = 0; i < ai->getNumComputers(); i++) {
        cComputer* rider = ai->getComputer(i);
        if (!rider || rider->isHuman()) continue; // one that stands in for the player (quick_race_ai)
        if (changed) rider->updateRiderDifficulty();
        rider->mForcedAttribLevel = ability < 0 ? 0 : ability > 11 ? 11 : ability;
        rider->PortAbility = kAbilityMark | rider->mForcedAttribLevel;
    }
}
