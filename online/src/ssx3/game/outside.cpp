// What stands in for the rest of SSX 3 (outside.h). Ours, but for the abilities, which are be/beintstat.cpp's.
#include "outside.h"

#include "ai/rider.h"
#include "be/beintbagt.h"
#include "eamath.h"

#include <cmath>

namespace ssx::online::ssx3::game {

cSSXApp* SSXApp = 0;

const char* const ControlStateNames[] = {"Cruise", "BoardPress", "Prewind", "Bump", "NaturalAir", "Spin", "Gate", "Railslide", "Wipeout", "Reset", "FinishLine", "Handplant", "UberGrind", "Void"};

float cSinCosTable::gSinCosTable[640];
static const bool sSinTableFilled = [] {
    for (int i = 0; i < 640; i++) {
        cSinCosTable::gSinCosTable[i] = static_cast<float>(std::sin(i * (3.14159265358979 / 256.0)));
    }
    return true;
}();

void note(eSoundCall what, cRider* rider, float a, int b)
{
    SSXApp->Heard.push_back({ what, a, b, rider ? rider->getMotionState() : 0, rider ? rider->SurfaceType : 0 });
}

int AITick() { return SSXApp->Game->AI->AITick; }
unsigned int _AIrand() { return SSXApp->Game->AI->Random.random(); }
float AIfrand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (_AIrand() & 0x7FFFFF) | 0x3F800000;
    return lo + (hi - lo) * (value.f - 1.0f);
}

static cWScriptMan sWScriptMan;
cWScriptMan* cWScriptMan::TheWScriptMan = &sWScriptMan;

// ---- be/

static cBE sBE;
static cBENewRaceInterface sNewRace;
static cBENewPlayerInterface sNewPlayer;
static cBECharacterInterface sCharacter;
static cBEStatInterface sStat;
static cBEMissionInterface sMission;
static cBEEconInterface sEcon;
static cBERewardInterface sReward;
static cBEAggressionInterface sAggression;

cBE* cBE::getBE() { return &sBE; }
cBEAggressionInterface* cBEAggressionInterface::getThis() { return &sAggression; }
cBEInterface* cBE::getInterface(eBE_Interface kind)
{
    switch (kind) {
    case kInt_Newrace: return &sNewRace;
    case kInt_Newplayer: return &sNewPlayer;
    case kInt_Character: return &sCharacter;
    case kInt_Stat: return &sStat;
    case kInt_BAGT: return cBEBAGTInterface::getThis();
    case kInt_Mission: return &sMission;
    case kInt_Economy: return &sEcon;
    case kInt_Reward: return &sReward;
    }
    return 0;
}

tBEGrabPointsDB cBELibrary::grabPointsDB[85];
tBEStatDefault cBELibrary::statDefault[10];
static const bool sLibraryReady = [] {
    initGrabPoints(cBELibrary::grabPointsDB);
    for (tBEStatDefault& s : cBELibrary::statDefault) {
        s.cMaxSpeed = s.cMaxAccel = s.cMaxTrick = s.cMaxEdging = s.cMaxSpin = s.cMaxToughness = s.cMaxStability = 11;
    }
    return true;
}();

int cBELibrary::getCharacterID(int) { return SSXApp->Build.CharacterID < 10 ? SSXApp->Build.CharacterID : 0; }
int cBENewPlayerInterface::getRiderCharID(int rider) const { return cBELibrary::getCharacterID(rider); }
float cBECharacterInterface::getScale(int) const { return SSXApp->Build.Scale; }
bool cBECharacterInterface::getIsGoofyFoot(int) const { return SSXApp->Build.IsGoofy; }
int cBECharacterInterface::getWeight(int) const { return SSXApp->Build.Weight; }

static float attrib(int level, int own, int most) { return static_cast<float>(level > 0 ? level : own) / most; }
#define STAT(member) SSXApp->Build.Stats.member, cBELibrary::statDefault[0]
float cBEStatInterface::getBrakingAttrib(int, int level) const { return SSXApp->Build.Fixed ? SSXApp->Build.Braking : attrib(level, STAT(cEdging).cMaxEdging); }
float cBEStatInterface::getEdgingAttrib(int, int level) const { return SSXApp->Build.Fixed ? SSXApp->Build.Edging : attrib(level, STAT(cEdging).cMaxEdging); }
float cBEStatInterface::getCollisionAttrib(int, int level) const { return attrib(level, STAT(cToughness).cMaxToughness); }
float cBEStatInterface::getStrikingAttrib(int, int level) const { return attrib(level, STAT(cToughness).cMaxToughness); }
float cBEStatInterface::getLandingAttrib(int, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getBalanceAttrib(int, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getRecoveryAttrib(int, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getAccelerationAttrib(int, int level) const { return SSXApp->Build.Fixed ? SSXApp->Build.Accel : attrib(level, STAT(cAccel).cMaxAccel); }
float cBEStatInterface::getSpeedAttrib(int, int level) const { return SSXApp->Build.Fixed ? SSXApp->Build.Speed : attrib(level, STAT(cSpeed).cMaxSpeed); }
float cBEStatInterface::getSpinAttrib(int, int level) const { return attrib(level, STAT(cSpin).cMaxSpin); }
float cBEStatInterface::getTrickAttrib(int, int level) const { return attrib(level, STAT(cTrick).cMaxTrick); }
#undef STAT

bool cBEStatInterface::shouldCelebrateTrick(int, int trick) const
{
    // the trick score a rider needs to celebrate, by stat level
    static const int minScore[11] = { 3000, 5000, 7000, 9000, 12000, 15000, 20000, 25000, 30000, 40000, 50000 };
    const tBEStatDB& s = SSXApp->Build.Stats;
    const int level = (s.cAccel + s.cEdging + s.cSpeed + s.cSpin + s.cToughness + s.cStability + s.cTrick) / 7 - 1;
    return trick >= minScore[level < 0 ? 0 : level > 10 ? 10 : level];
}

} // namespace ssx::online::ssx3::game
