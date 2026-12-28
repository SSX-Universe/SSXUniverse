#include "outside.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "camera/bxcamera.h"
#include "render/particleman.h"

namespace ssx::online::ssx1::ride {
cRace* cRace::Now = 0;

cRace::cRace()
{
    AppMan.Game = &Game;
    Game.AI = &AI;
    Game.SnowCache = &Surfaces;
    Game.OverlayMan = &Overlays;
    Game.EffectsLoader = &Effects;
    Game.ParticleMan = Particles = new cParticleMan;
    Surfaces.init();
    enter();
    Camera = new cBxCamera;
    Game.Views[0].Camera = Camera;
}

cRace::~cRace()
{
    delete Particles;
    for (tGameView& view : Game.Views) {
        delete view.Camera; // the first is `Camera`
    }
    if (Now == this) {
        Now = 0;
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

void cBXAudio::SayTrick(const tTrickNameDef* trick, int points)
{
    note(kHeard_SayTrick, 0, 0.0f, points);
    Heard.back().Trick = static_cast<int>(Tricks.size());
    Tricks.push_back(*trick);
}

// ---- The course

int findRailCrossing(cCourseData* table, const t4Vector& position, const t4Vector&, tIntersectInfo* info)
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

bool testSolidHit(cCourseData* table, cWorldIntersectType* test, tIntersectInfo* info)
{
    if (terrainIntersect(table, test, info, 0) > 0.0f) {
        return true;
    }
    return staticObjectIntersect(table, test, info) > 0.0f && info->Inst && info->Inst->IsSolid;
}

void onInstanceCollide(tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* hit, const tIntersectInfo*)
{
    cRace::Now->Course->meetObject(*rider, *inst, *hit);
}

// bx/bxutil.h, on the race's own numbers
static float oneToTwo(unsigned int bits)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (bits & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return value.f;
}

float AIfrand(float lo, float hi) { return lo + (hi - lo) * (oneToTwo(_AIrand()) - 1.0f); }
float AIrangernd(float centre, float range) { return centre + range * AIfrand(-1.0f, 1.0f); }
float frand(float range) { return (oneToTwo(BXrand()) - 1.0f) * range; }
float frand(float lo, float hi) { return lo + (hi - lo) * (oneToTwo(BXrand()) - 1.0f); }
float FXfrand(float range) { return (oneToTwo(FXrand()) - 1.0f) * range; }
float FXfrand(float lo, float hi) { return lo + (hi - lo) * (oneToTwo(FXrand()) - 1.0f); }

int getShowoffMedal(int points, int)
{
    for (int i = 0; i < 3; i++) {
        if (points >= cRace::Now->MedalPoints[i]) {
            return i;
        }
    }
    return kMedalNone;
}

bool port_rule_boost(const cBoarder* rider) { return cRace::Now->Rules.Boost && rider->Driver != kDriver_Computer; }
bool port_rule_speed(const cBoarder* rider) { return cRace::Now->Rules.Speed && rider->Driver != kDriver_Computer; }

} // namespace ssx::online::ssx1::ride
