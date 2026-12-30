#include "outside.h"
#include "ai/animbanks.h"
#include "ai/aggressionmanager.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "ai/trickname.h"
#include "render/particleman.h"

namespace ssx::online::tricky::ride {
cAppMan* cAppMan::TheAppMan = 0;
cRace* cRace::Now = 0;

cRace::cRace()
{
    AppMan.Game = &Game;
    Game.AI = &AI;
    Game.SnowCache = &Surfaces;
    Game.OverlayMan = &Overlays;
    Game.CourseConf = &CourseConf;
    CourseConf.RiderBrightness = 1.0f;
    AppMan.GraphicsMan = &Graphics;
    AppMan.EffectsLoader = &Effects;
    Game.ParticleMan = Particles = new cParticleMan;
    Aggression = new cAggressionManager;
    Surfaces.init();
    enter();
    Camera = new cBxCamera;
    Game.Views[0].Camera = Camera;
}

cRace::~cRace()
{
    delete Aggression;
    delete Particles;
    for (tGameView& view : Game.Views) {
        delete view.Camera; // the first is `Camera`
    }
    if (Now == this) {
        Now = 0;
        cAppMan::TheAppMan = 0;
    }
}

void cRace::addView(int index)
{
    if (!Game.Views[index].Camera) {
        Game.Views[index].Camera = new cBxCamera;
    }
}

void cRace::enter()
{
    Now = this;
    cAppMan::TheAppMan = &AppMan;
}

void cBXAudio::note(eHeard what, const cBoarder* rider, float amount, int number, const cBoarder* other)
{
    enum { kMostKept = 256 }; // of a few steps: what is older when nobody listens is of no use to anyone
    if (Heard.size() >= kMostKept) {
        Heard.erase(Heard.begin());
    }
    tHeard heard = { what, rider ? rider->AIIndex : -1, amount, number, other ? other->AIIndex : -1 };
    Heard.push_back(heard);
}

void cBXAudio::SayTrick(cBoarder* rider, const tTrickNameDef* trick, int points)
{
    note(kHeard_Trick, rider, 0.0f, points);
    Heard.back().Trick = static_cast<int>(Tricks.size());
    Tricks.push_back(*trick);
}

void cBXAudio::WipeoutSlideStart(cWipeOutMotion* wipeout)
{
    note(kHeard_SlideStart, wipeout);
}

void SayPunch(cBXAudio* audio, cBoarder* rider) { audio->note(kHeard_SayPunch, rider); }
void PlayBumpSpeech(cBXAudio* audio, cBoarder* rider, cBoarder* opponent, int hard, int quiet) { audio->note(kHeard_SayBump, rider, static_cast<float>(quiet), hard, opponent); }
void SayKnockdown(cBXAudio* audio, cBoarder* rider, cBoarder* opponent) { audio->note(kHeard_SayKnockdown, rider, 0.0f, 0, opponent); }
void SayBumped(cBXAudio* audio, cBoarder* rider, int isSpun) { audio->note(kHeard_SayBumped, rider, 0.0f, isSpun); }
void SayBadReaction(cBXAudio* audio, cBoarder* rider) { audio->note(kHeard_SayBad, rider); }
void SayGoodReaction(cBXAudio* audio, cBoarder* rider, float amount) { audio->note(kHeard_SayGood, rider, amount); }
void SayUberTrick(cBXAudio* audio, cBoarder* rider) { audio->note(kHeard_SayUber, rider); }
void SayRepeatedTrick(cBXAudio* audio, cBoarder* rider) { audio->note(kHeard_SayRepeated, rider); }
void SayScoreEvent(cBXAudio* audio, cBoarder* rider, int type, int value) { audio->note(kHeard_SayScore, rider, static_cast<float>(value), type); }
void SayToRider(cBXAudio* audio, cBoarder* rider, cBoarder* opponent) { audio->note(kHeard_SayTo, rider, 0.0f, 0, opponent); }

// ---- The course

bool splineIntersect(cCourseData* table, const t4Vector& position, const t4Vector&, tIntersectInfo* info)
{
    return table->findRail(position, *info);
}

float terrainIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info, tIntHint*)
{
    return table->hitTerrain(*test, *info);
}

float staticObjectIntersect(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info)
{
    return table->hitObject(*test, *info);
}

bool hitsSolid(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info)
{
    if (terrainIntersect(table, test, info, 0) > 0.0f) {
        return true;
    }
    return staticObjectIntersect(table, test, info) > 0.0f && info->Inst && info->Inst->IsSolid && info->Inst->Mass != 0.0f;
}

void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* hit, const tIntersectInfo*)
{
    cRace::Now->Course->meetObject(*rider, *inst, *hit);
}

// bx/random.cpp and bx/bxutil.h, on the race's own numbers
float AIfrand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (_AIrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return lo + (hi - lo) * (value.f - 1.0f);
}

float AIrangernd(float centre, float range)
{
    return centre + range * AIfrand(-1.0f, 1.0f);
}

float frand(float range)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return (value.f - 1.0f) * range;
}

float FXfrand(float range)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (FXrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return (value.f - 1.0f) * range;
}

float FXfrand(float lo, float hi)
{
    return lo + FXfrand(hi - lo);
}

tTrickKeys gTrickKeys[RIDER_COUNT][TRICKS_PER_RIDER];

bool port_rule_boost(const cBoarder*) { return cRace::Now->Rules.Boost == 1; }
bool port_rule_speed(const cBoarder*) { return cRace::Now->Rules.Speed; }
float airGravity() { return cRace::Now->Rules.AirGravity; }
bool noBoost() { return cRace::Now->Rules.Boost == 2; }

// What the course sounds like is its own (course_life.h).
void cBoarder::updateWorldSounds() {}

} // namespace ssx::online::tricky::ride
