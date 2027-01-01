// What stands in for the rest of SSX 3 (outside.h). Ours, but for the abilities, which are be/beintstat.cpp's.
#include "outside.h"
#include "main/crowdman2d.h"
#include "object/crowdman3d.h"

#include "ai/rider.h"
#include "be/beintbagt.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "object/instancenode.h"
#include "object/railmannode.h"
#include "object/particlenode.h"
#include "ai/focusbox.h"
#include "wscript/wscriptman.h"
#include "main/sectionman.h"
#include "world/world.h"
#include "world/wscriptcache.h"
#include "worldpainter/worldpainterman.h"
#include "worldpainter/worldpainterquery.h"
#include "ssx/core/log.h"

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
        SSXApp->Heard[index].push_back({ what, a, b, rider ? rider->getMotionState() : 0, rider ? rider->SurfaceType : 0, rider ? rider->UberState : 0 });
    }
}

// A rider hit a thing on the course (ai/ridercollide.cpp): the sounds know which things sound when hit, and how.
void cSoundNotes::CollisionSound(const cRider* rider, tInstanceRecord* inst, int mesh)
{
    cRider* hit = const_cast<cRider*>(rider);
    const unsigned int id = onlineInstanceId(inst);
    if (id != 0xFFFFFFFF && hit->AIIndex >= 0) {
        SSXApp->Heard[hit->AIIndex].push_back({ kSC_CollisionSound, 0.0f, mesh, hit->getMotionState(), hit->SurfaceType, hit->UberState, id, 0.0f, 0.0f, 0.0f });
    }
}

// Which riders are behind and ahead, and who bumped whom, go by their AIIndex.
void cSoundNotes::ChangePosition(cRider* rider, cRider* behind, cRider* ahead, int ranking, int place)
{
    note(kSC_ChangePosition, rider, static_cast<float>(ranking), place);
    if (rider->AIIndex >= 0 && !SSXApp->Heard[rider->AIIndex].empty()) {
        SSXApp->Heard[rider->AIIndex].back().With = behind ? behind->AIIndex : -1;
        SSXApp->Heard[rider->AIIndex].back().With2 = ahead ? ahead->AIIndex : -1;
    }
}

void cSoundNotes::PlayBumpSpeech(cRider* attacker, cRider* victim, int arg3, int knockdown)
{
    note(kSC_PlayBumpSpeech, victim, 0.0f, (arg3 ? 1 : 0) | (knockdown ? 2 : 0));
    if (victim->AIIndex >= 0 && !SSXApp->Heard[victim->AIIndex].empty()) {
        SSXApp->Heard[victim->AIIndex].back().With = attacker ? attacker->AIIndex : -1;
    }
}

// cSSXAudio's of that name (sound/ssxAudio.cpp); what comes of it is the sounds' (../sounds.cpp).
// ONLINE: with several players here only for the first of them in the race, whom the mix and the music go by in the game too
// (GetFocusRider(-1)), and while somebody else is watched for them, on the part of the mountain that they are on.
void cSoundNotes::UpdateAudioWorldPainter(cRider* pRider)
{
    const int followed = SSXApp->Followed;
    if ((followed >= 0 ? pRider->AIIndex != followed : !pRider->isLocalHuman()) || !MusicQuery || !MixQuery) {
        return;
    }
    cAI* ai = SSXApp->Game->AI;
    for (int i = 0; i < ai->getNumRiders() && followed < 0; i++) {
        cRider* other = ai->getRider(i);
        if (other && other != pRider && other->isLocalHuman() && (other->RaceRanking < pRider->RaceRanking || (other->RaceRanking == pRider->RaceRanking && other->AIIndex < pRider->AIIndex))) {
            return;
        }
    }
    t4Vector position = pRider->getPosition();
    const unsigned int current = cWorldPainterMan::m_iCurrSection;
    if (followed >= 0 && SSXApp->PaintedSection[followed] >= 0) {
        cWorldPainterMan::m_iCurrSection = SSXApp->PaintedSection[followed];
    }
    tWPInGameData* music = MusicQuery->queryPosition(position.x, position.y, -99999.0f);
    int type = music->Type(), value = music->Value();
    int mix = MixQuery->queryPosition(position.x, position.y, -99999.0f)->MixPreset();
    cWorldPainterMan::m_iCurrSection = current;
    if (mix != PaintedMix || type != PaintedType || value != PaintedValue) {
        PaintedMix = mix, PaintedType = type, PaintedValue = value;
        SSXApp->Heard[0].push_back({ kSC_Painted, static_cast<float>(type), value, 0, 0, 0, static_cast<unsigned int>(mix) });
    }
}

void cSoundNotes::PaintAnew()
{
    PaintedMix = PaintedType = PaintedValue = -2;
    for (cWorldPainterQuery* query : { MusicQuery, MixQuery }) {
        if (query) query->m_data->m_wpTravelDistance = -99999.0f;
    }
}

void noteWorld(eSoundCall what, unsigned int id, int b, const t4Vector* at)
{
    SSXApp->Heard[0].push_back({ what, 0.0f, b, 0, 0, 0, id, at ? at->x : 0.0f, at ? at->y : 0.0f, at ? at->z : 0.0f });
}

void cSoundNotes::Avalanche(bool start)
{
    SSXApp->Heard[0].push_back({ kSC_Avalanche, 0.0f, start ? 1 : 0, 0, 0, 0 });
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

// visualfx/renderstateman.cpp's wind, on a course that isn't the game's own world.
namespace {
cSSXApp::tWind& windOf(int rider)
{
    static cSSXApp::tWind none;
    if (rider < 0 || rider >= PORT_MAX_RIDERS) {
        none = {};
        return none;
    }
    return SSXApp->Wind[rider];
}
} // namespace

void onlineUpdateWind(int rider, float x, float y)
{
    cSSXApp::tWind& wind = windOf(rider);
    float speed = 0.0f, rotation = 0.0f, part = 1.0f;
    if (!onlineWind(x, y, speed, rotation, part)) {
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
float onlineWindSpeed(int rider) { return windOf(rider).Speed; }
float onlineWindRotation(int rider) { return windOf(rider).Rotation; }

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
    case kInt_Network: { static cBENetworkInterface network; return &network; }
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

const tBELocationDB* cBENewRaceInterface::getLocation() const { return &cBELibrary::locationDB[SSXApp->Location]; }

eBELocationID cBENewRaceInterface::getLocationIDFromScript(int script) const
{
    for (int i = 0; i < kMAX_LOCATIONS; i++) {
        if (cBELibrary::locationDB[i].scriptID == script) {
            return cBELibrary::locationDB[i].locationID;
        }
    }
    return kLOCATION_DEBUG;
}

// The number at the end of a course's name.
eBEPeakID cBENewRaceInterface::getLocationPeak() const { return PeakOfLocation(SSXApp->Location); }

eBEPeakID PeakOfLocation(eBELocationID location)
{
    switch (location) {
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

// be/beintnewrace.cpp
const char* cBENewRaceInterface::getSectionFile(int section) const { return cBELibrary::sectionDB[section].fileName; }
eBESectionType cBENewRaceInterface::getSectionType(int section) const { return cBELibrary::sectionDB[section].type; }

cRandom& worldRandom()
{
    static cRandom random;
    return random;
}

// bx/appman.cpp: the race's clocks, which its cSSXApp keeps (../stage.cpp).
cAppMan* cAppMan::TheAppMan = 0;

// main/game.cpp, without the crowds, which aren't copied yet.
void cGame::sectionLoaded(unsigned int section)
{
    ssx::log::Detail("SSX 3: the world's section {} is loaded", World ? World->getSectionName(section) : "?");
    if (AI != 0 && AI->getFocusMan() != 0) {
        AI->getFocusMan()->forceupdate();
    }
    // ONLINE: the challenges of a section put their things away as soon as it is there, not only once the race has come to
    // it (cSectionMan::changeMode): it can be seen before, and other riders may be in it.
    if (cWScriptMan::TheWScriptMan != 0 && World != 0 && World->getWScriptCache()->isResolved(section)) {
        cWScriptMan::TheWScriptMan->updateWorld();
    }
}

int cGame::sectionOfWorld(int worldSection)
{
    return SectionMan != 0 ? SectionMan->getBESectionIDFromWorldSectionID(worldSection) : CourseSection;
}

void cGame::sectionUnloading(unsigned int section)
{
    ssx::log::Detail("SSX 3: the world's section {} goes", World ? World->getSectionName(section) : "?");
    cRailManNode::unloadSection(section);
    if (TheCrowdMan2d != 0) {
        TheCrowdMan2d->removeSection(section);
    }
    if (TheCrowdMan3d != 0) {
        TheCrowdMan3d->removeSection(section);
    }
    if (cMultiParticleMan::TheMultiParticleMan != 0) {
        cMultiParticleMan::TheMultiParticleMan->unloadSection(section);
    }
    cBucketMan& buckets = *SSXApp->Buckets;
    buckets.mergeBucket(1);
    buckets.purgeBucket(1, section);
    buckets.purgeBucket(8, section);
    if (AI != 0 && AI->getFocusMan() != 0) {
        AI->getFocusMan()->purgesection(section);
        AI->getFocusMan()->purgesection(0x80);
    }
    cWScriptMan::TheWScriptMan->unloadSection(section);
}

} // namespace ssx::online::ssx3::game
