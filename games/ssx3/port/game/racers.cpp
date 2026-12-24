// How good the computer riders are (Settings > Games > SSX 3 > Event), for ps2/riders.h.
#include "common.h"
#include "ai/ai.h"
#include "ai/computer.h"
#include "main/game.h"
#include "main/ssxapp.h"
#include "ps2/riders.h"
#include "replay/replay.h"

#include "port_game.h"
#include "race_rules.h"

namespace {

// cRiderState::PortAbility: the level, marked, as replays saved before it existed have anything there.
constexpr int kAbilityMark = 0x41420000;
constexpr int kAbilityLevel = 0xFF;
constexpr int kImpossible = 0x100; // and whether the rider has what comes with the Impossible difficulty

struct Skill {
    int level = -1; // eBEDifficultyLevel, or -1 for the game's own
    bool expert = false;
    bool wait = true;
    bool operator!=(const Skill& o) const { return level != o.level || expert != o.expert || wait != o.wait; }
};
Skill g_used; // as the riders of the race were last given it

Skill skill_of(const port::RaceRules& rules)
{
    using R = port::RaceRules;
    Skill s;
    s.expert = rules.difficulty == R::kExpert || rules.difficulty == R::kImpossible;
    s.level = rules.difficulty == R::kEasy     ? 0
              : rules.difficulty == R::kMedium ? 1
              : rules.difficulty == R::kHard || s.expert ? 2
                                                         : -1;
    s.wait = rules.racersWait != 0;
    return s;
}

bool wants_impossible()
{
    return port::race_rules().difficulty == port::RaceRules::kImpossible;
}

Skill wanted_skill()
{
    return skill_of(port::race_rules());
}

} // namespace

void port_racers_wanted(port::RaceRules* rules)
{
    using R = port::RaceRules;
    static const char* const kNames[] = {"original", "easy", "medium", "hard", "expert", "impossible"};
    rules->difficulty = R::kOriginal;
    for (uint8_t i = R::kEasy; i <= R::kImpossible; i++) {
        if (port::option_is("racer_difficulty", kNames[i])) rules->difficulty = i;
    }
    const int ability = rules->difficulty == R::kImpossible ? 11 : port::option_int("racer_ability", 0); // "original" is 0
    rules->ability = (uint8_t)(ability < 0 ? 0 : ability > 11 ? 11 : ability);
    rules->racersWait = port::option_on("racers_wait", true) ? 1 : 0;
}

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
    rider->mForcedAttribLevel = (ability & ~(kAbilityLevel | kImpossible)) == kAbilityMark ? ability & kAbilityLevel : 0;
}

bool port_racer_impossible(const cRider* rider)
{
    return rider->isComputer() && !rider->isHuman() && (rider->PortAbility & ~kAbilityLevel) == (kAbilityMark | kImpossible);
}

// How fast a rider's time runs. The game speeds up those more than 500 m behind the player, up to the finish's last
// 500 m. These always go 15% faster, and up to 60% the closer the player is to getting away from them, all the way.
bool port_racer_warp(const cRider* rider, float lead, float* warp)
{
    if (!port_racer_impossible(rider)) return false;
    const float shortOf30m = 3000.0f - lead;
    *warp = shortOf30m <= 0.0f ? 1.15f : ps2_min(1.15f + shortOf30m / 20000.0f, 1.6f);
    return true;
}

int port_racer_score(int score)
{
    return score > 0 && wants_impossible() ? score * 2 : score;
}

// After every update of a race. A replay has all of this in its saved states, so it only follows the changes between them.
void port_update_racers(cAI* ai)
{
    if (!ai) return;
    const port::RaceRules& rules = port::race_rules();
    const Skill skill = skill_of(rules);
    bool changed;
    if (SSXApp->getGame()->getReplay()->isPlayback()) {
        port::RaceRules before;
        if (!port::race_rules_changed_in_replay(&before)) return;
        changed = skill != skill_of(before);
    } else {
        changed = skill != g_used;
        g_used = skill;
    }
    for (int i = 0; i < ai->getNumComputers(); i++) {
        cComputer* rider = ai->getComputer(i);
        if (!rider || rider->isHuman()) continue; // one that stands in for the player (quick_race_ai)
        if (changed) rider->updateRiderDifficulty();
        rider->mForcedAttribLevel = rules.ability;
        rider->PortAbility = kAbilityMark | (wants_impossible() ? kImpossible : 0) | rules.ability;
    }
}
