// What stands in for the rest of SSX 3 (outside.h). Ours, but for the abilities, which are be/beintstat.cpp's.
#include "outside.h"

#include "ai/rider.h"
#include "be/beintbagt.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "object/instancenode.h"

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
    const int index = rider ? rider->AIIndex : SSXApp->Current;
    if (index >= 0) {
        SSXApp->Heard[index].push_back({ what, a, b, rider ? rider->getMotionState() : 0, rider ? rider->SurfaceType : 0 });
    }
}

void cSoundNotes::RiderCollision(cRider* rider, cRider* other) { note(kSC_RiderCollision, rider, ~(rider->getVelocity() + other->getVelocity())); }

int AITick() { return SSXApp->Game->AI->AITick; }
// Without a race somebody stands in a menu, where nothing is left to chance.
unsigned int _AIrand() { return SSXApp ? SSXApp->Game->AI->Random.random() : 0; }
float AIfrand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (_AIrand() & 0x7FFFFF) | 0x3F800000;
    return lo + (hi - lo) * (value.f - 1.0f);
}

// visualfx/renderstateman.cpp and worldpainter/worldpainterquery.cpp, of which only the wind matters to riders.
void cRenderStateMan::update(eRenderStateQueryId rider, float x, float y, float)
{
    cSSXApp::tWind& wind = SSXApp->Wind[rider];
    float speed = 0.0f, rotation = 0.0f, part = 1.0f;
    if (!SSXApp->Game->Nash->wind(x, y, speed, rotation, part)) {
        wind = {};
        return;
    }
    if (!wind.Known) {
        part = 1.0f;
    }
    wind.Known = true;
    wind.Speed += (speed - wind.Speed) * part;
    wind.Rotation += (rotation - wind.Rotation) * part;
}
float cRenderStateMan::PlayerWindIntensity(eRenderStateQueryId rider) { return SSXApp->Wind[rider].Speed; }
float cRenderStateMan::WindRotation(eRenderStateQueryId rider) { return SSXApp->Wind[rider].Rotation; }

// wscript/wscriptman.cpp, without the mountain's challenges.
static cWScriptMan sWScriptMan;
cWScriptMan* cWScriptMan::TheWScriptMan = &sWScriptMan;

void cWScriptMan::runOf(tInstanceRecord* instance, int which)
{
    if (instance->Programs[which] < 0) {
        return;
    }
    tInstanceRecord* previous = Inst;
    Inst = instance;
    cWorld::getTheWorld()->run(instance->Programs[which]);
    Inst = previous;
}

bool cWScriptMan::hasOnFocusScript(tInstanceRecord* instance) const { return instance->Programs[1] >= 0; }
bool cWScriptMan::hasOnLoseFocusScript(tInstanceRecord* instance) const { return instance->Programs[3] >= 0; }
bool cWScriptMan::hasOnExpireScript(tInstanceRecord* instance) const { return instance->Programs[4] >= 0; }
void cWScriptMan::doOnInitScript(tInstanceRecord* instance) { runOf(instance, 0); }
void cWScriptMan::doOnFocusScript(tInstanceRecord* instance) { runOf(instance, 1); }
void cWScriptMan::doOnLoseFocusScript(tInstanceRecord* instance) { runOf(instance, 3); }
void cWScriptMan::doOnExpireScript(tInstanceRecord* instance) { runOf(instance, 4); }
void cWScriptMan::doOnFrameUpdateScript(tInstanceRecord* instance) { runOf(instance, 5); }

void cWScriptMan::doOnCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cRider* being)
{
    tInstanceRecord* instance = intersect->Inst;
    if (instance == 0 || instance->m_pModel == 0) {
        return;
    }
    instance->Touched = true;
    Being = being->getAIIndex();
    CollideInfo = collide;
    IntersectInfo = intersect;
    runOf(instance, 2);
    if (instance->m_pActiveNode) {
        instance->m_pActiveNode->setDebounce(0.5f);
    }
    Being = -1;
    CollideInfo = 0;
    IntersectInfo = 0;
}

void cWScriptMan::upFocusScript(tInstanceRecord* instance)
{
    if (instance->m_pActiveNode == 0) {
        doOnFocusScript(instance);
    }
}

void cWScriptMan::downFocusScript(tInstanceRecord* instance)
{
    if (instance->m_pActiveNode != 0 && instance->m_pActiveNode->ObjNodeType == ATYPE_DEAD) {
        return;
    }
    if (hasOnLoseFocusScript(instance)) {
        doOnLoseFocusScript(instance);
    } else if (instance->m_pActiveNode != 0) {
        instance->m_pActiveNode->loseFocus();
    }
}

// ---- be/

static cBE sBE;
static cBENewRaceInterface sNewRace;
static cBENewPlayerInterface sNewPlayer;
static cBECharacterInterface sCharacter;
static cBEStatInterface sStat;
static cBEMissionInterface sMission;
static cBEEconInterface sEcon;
static cBERewardInterface sReward;

cBE* cBE::getBE() { return &sBE; }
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

const tBELocationDB* cBENewRaceInterface::getLocation() const
{
    static tBELocationDB here;
    here.locationID = SSXApp->Location;
    return &here;
}

// The number at the end of a course's name.
eBEPeakID cBENewRaceInterface::getLocationPeak() const
{
    switch (SSXApp->Location) {
    case kLOCATION_ARA1: case kLOCATION_ASS1: case kLOCATION_ABA1: case kLOCATION_BHP1: case kLOCATION_ABC1: return kPEAK_1;
    case kLOCATION_BRA2: case kLOCATION_DSS2: case kLOCATION_CBA2: case kLOCATION_CHP2: case kLOCATION_DBC2: return kPEAK_2;
    default: return kPEAK_3;
    }
}

static const tRiderBuild& buildOf(int rider) { return SSXApp->Build[rider < 0 ? 0 : rider]; }
int cBELibrary::getCharacterID(int rider) { return buildOf(rider).CharacterID < 10 ? buildOf(rider).CharacterID : 0; }
int cBELibrary::getCheatCharacterID(int rider) { return buildOf(rider).CharacterID < 10 ? 0 : buildOf(rider).CharacterID; }
int cBENewPlayerInterface::getRiderCheatCharID(int rider) const { return cBELibrary::getCheatCharacterID(rider); }
int cBENewPlayerInterface::getRiderCharID(int rider) const { return cBELibrary::getCharacterID(rider); }
int cBENewPlayerInterface::getDifficultyLevel(bool) const { return SSXApp->Difficulty; }
float cBECharacterInterface::getScale(int rider) const { return buildOf(rider).Scale; }
bool cBECharacterInterface::getIsGoofyFoot(int rider) const { return buildOf(rider).IsGoofy; }
int cBECharacterInterface::getWeight(int rider) const { return buildOf(rider).Weight; }

static float attrib(int level, int own, int most) { return static_cast<float>(level > 0 ? level : own) / most; }
#define STAT(member) buildOf(rider).Stats.member, cBELibrary::statDefault[0]
float cBEStatInterface::getBrakingAttrib(int rider, int level) const { return buildOf(rider).Fixed ? buildOf(rider).Braking : attrib(level, STAT(cEdging).cMaxEdging); }
float cBEStatInterface::getEdgingAttrib(int rider, int level) const { return buildOf(rider).Fixed ? buildOf(rider).Edging : attrib(level, STAT(cEdging).cMaxEdging); }
float cBEStatInterface::getCollisionAttrib(int rider, int level) const { return attrib(level, STAT(cToughness).cMaxToughness); }
float cBEStatInterface::getStrikingAttrib(int rider, int level) const { return attrib(level, STAT(cToughness).cMaxToughness); }
float cBEStatInterface::getLandingAttrib(int rider, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getBalanceAttrib(int rider, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getRecoveryAttrib(int rider, int level) const { return attrib(level, STAT(cStability).cMaxStability); }
float cBEStatInterface::getAccelerationAttrib(int rider, int level) const { return buildOf(rider).Fixed ? buildOf(rider).Accel : attrib(level, STAT(cAccel).cMaxAccel); }
float cBEStatInterface::getSpeedAttrib(int rider, int level) const { return buildOf(rider).Fixed ? buildOf(rider).Speed : attrib(level, STAT(cSpeed).cMaxSpeed); }
float cBEStatInterface::getSpinAttrib(int rider, int level) const { return attrib(level, STAT(cSpin).cMaxSpin); }
float cBEStatInterface::getTrickAttrib(int rider, int level) const { return attrib(level, STAT(cTrick).cMaxTrick); }
#undef STAT

void cBEStatInterface::setStatLevel(int rider, int level)
{
    const signed char all = static_cast<signed char>(level);
    SSXApp->Build[rider].Stats = { all, all, all, all, all, all, all };
}

bool cBEStatInterface::shouldCelebrateTrick(int rider, int trick) const
{
    // the trick score a rider needs to celebrate, by stat level
    static const int minScore[11] = { 3000, 5000, 7000, 9000, 12000, 15000, 20000, 25000, 30000, 40000, 50000 };
    const tBEStatDB& s = buildOf(rider).Stats;
    const int level = (s.cAccel + s.cEdging + s.cSpeed + s.cSpin + s.cToughness + s.cStability + s.cTrick) / 7 - 1;
    return trick >= minScore[level < 0 ? 0 : level > 10 ? 10 : level];
}

} // namespace ssx::online::ssx3::game
