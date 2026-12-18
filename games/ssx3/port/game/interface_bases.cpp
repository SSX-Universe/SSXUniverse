// Bodies for the virtual methods of the game's interface base classes. Every class derived from these overrides
// each of the methods below in retail (checked against the retail vtables, listed per class), so retail has no
// body for them; the base classes only describe an interface. The decomp declares them virtual but not pure, so a
// native link still needs a body for each (the base vtables the compiler emits point at them).
//
// None of these should ever run. Each logs once that it was called and returns a neutral value. When the decomp
// makes a method pure (= 0) or gives it a body, delete it here.
#include "../core/log.h"

#include "ai/ai.h"
#include "be/be.h"
#include "bx/replayframe.h"
#include "camera/cameratarget.h"
#include "camera/trigger/cameratriggeractions.h"
#include "intersect/worldinttypes.h"
#include "scripter/scriptentity.h"
#include "scripter/ssxscriptengine.h"
#include "sound/soundsys.h"

namespace {

// Logs the first call of an interface method that should never be called.
void reportInterfaceCall(bool& reported, const char* method)
{
    if (!reported) {
        reported = true;
        PORT_LOGE("interface method %s called: retail has no body for it (port/game/interface_bases.cpp)", method);
    }
}

// The value an interface method returns that has to return a vector by reference.
const t4Vector kZeroVector(0.0f, 0.0f, 0.0f, 0.0f);

} // namespace

#define INTERFACE_CALLED(method)                                                                                    \
    do {                                                                                                           \
        static bool reported;                                                                                      \
        reportInterfaceCall(reported, method);                                                                     \
    } while (0)

// --- cBEState (be/be.h): overridden by cBEPreRaceState, cBERaceState and cBEPostRaceState -------------------------

cBEInterface* cBEState::getInterface(eBE_Interface kind)
{
    INTERFACE_CALLED("cBEState::getInterface");
    return 0;
}

void cBEState::purgeState()
{
    INTERFACE_CALLED("cBEState::purgeState");
}

void cBEState::onExit()
{
    INTERFACE_CALLED("cBEState::onExit");
}

void cBEState::onEnter()
{
    INTERFACE_CALLED("cBEState::onEnter");
}

// --- cInSeqComm (scripter/ssxscriptengine.h): overridden by cBXScriptEngine (_vt$15cBXScriptEngine$10cInSeqComm) ---

void cInSeqComm::OnInSeqPlay(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqPlay");
}

void cInSeqComm::OnInSeqUpdate(cScriptPlayerMain* pPlayer, float currFrame, float frameDelta)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqUpdate");
}

void cInSeqComm::OnInSeqPlayStopping(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqPlayStopping");
}

void cInSeqComm::OnInSeqStop(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqStop");
}

bool cInSeqComm::OnInSeqLoop(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqLoop");
    return false;
}

cInSeqCommEntity* cInSeqComm::OnInSeqRequestEntityCommInterface(cScriptPlayerEntity* pEntity, int type)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqRequestEntityCommInterface");
    return 0;
}

void cInSeqComm::OnInSeqRemoteDisconnect()
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqRemoteDisconnect");
}

void cInSeqComm::OnInSeqRemoteMessageSend(const char* message, int size)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqRemoteMessageSend");
}

void cInSeqComm::OnInSeqRemoteScriptPlayerReady(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqRemoteScriptPlayerReady");
}

void cInSeqComm::OnInSeqRemoteScriptPlayerDiscard(cScriptPlayerMain* pPlayer)
{
    INTERFACE_CALLED("cInSeqComm::OnInSeqRemoteScriptPlayerDiscard");
}

bool cInSeqComm::IsInSeqReadyForRemotePlayCommands(int&)
{
    INTERFACE_CALLED("cInSeqComm::IsInSeqReadyForRemotePlayCommands");
    return false;
}

// --- cInSeqCommEntity (scripter/scriptentity.h): overridden by cScriptEntity and cScriptEntityCamera -------------

void cInSeqCommEntity::OnInSeqLock(cScriptPlayerEntity* entity, int arg)
{
    INTERFACE_CALLED("cInSeqCommEntity::OnInSeqLock");
}

void cInSeqCommEntity::OnInSeqRelease(cScriptPlayerEntity* entity, int arg)
{
    INTERFACE_CALLED("cInSeqCommEntity::OnInSeqRelease");
}

void cInSeqCommEntity::OnInSeqKeyEvent(cScriptPlayerEntity* pEntity, int type, float time, int key)
{
    INTERFACE_CALLED("cInSeqCommEntity::OnInSeqKeyEvent");
}

void cInSeqCommEntity::OnInSeqUpdate(cScriptPlayerEntity* pEntity, int type, float time, float deltaTime, int frame)
{
    INTERFACE_CALLED("cInSeqCommEntity::OnInSeqUpdate");
}

// --- cScriptPlayerChannel (scripter/scriptentity.h): overridden by the Object, Event, Block and Spline channels ----

bool cScriptPlayerChannel::Play(const char* pScriptData, cScriptPlayerEntity* pOwner, int& events)
{
    INTERFACE_CALLED("cScriptPlayerChannel::Play");
    return false;
}

void cScriptPlayerChannel::Stop()
{
    INTERFACE_CALLED("cScriptPlayerChannel::Stop");
}

bool cScriptPlayerChannel::Update(float currFrame, float frameDelta, int& eventBits)
{
    INTERFACE_CALLED("cScriptPlayerChannel::Update");
    return false;
}

void* cScriptPlayerChannel::GetValue()
{
    INTERFACE_CALLED("cScriptPlayerChannel::GetValue");
    return 0;
}

void* cScriptPlayerChannel::GetCustom()
{
    INTERFACE_CALLED("cScriptPlayerChannel::GetCustom");
    return 0;
}

int cScriptPlayerChannel::GetNextKeyFrame()
{
    INTERFACE_CALLED("cScriptPlayerChannel::GetNextKeyFrame");
    return 0;
}

int cScriptPlayerChannel::GetType()
{
    INTERFACE_CALLED("cScriptPlayerChannel::GetType");
    return 0;
}

cScriptPlayerEntity* cScriptPlayerChannel::GetOwner()
{
    INTERFACE_CALLED("cScriptPlayerChannel::GetOwner");
    return 0;
}

bool cScriptPlayerChannel::IsPlaying()
{
    INTERFACE_CALLED("cScriptPlayerChannel::IsPlaying");
    return false;
}

// --- cSoundManager (sound/soundsys.h): overridden by cPS2SoundManager ------------------------------------------

void cSoundManager::Init(eSOUNDDEF_MODE mode)
{
    INTERFACE_CALLED("cSoundManager::Init");
}

eSOUNDMANAGER_SETMODE cSoundManager::SetMode(eSOUNDDEF_MODE mode)
{
    INTERFACE_CALLED("cSoundManager::SetMode");
    return keSOUNDMANAGER_SETMODE_FAIL;
}

void cSoundManager::Shutdown()
{
    INTERFACE_CALLED("cSoundManager::Shutdown");
}

int cSoundManager::AllocSoundMem(int size)
{
    INTERFACE_CALLED("cSoundManager::AllocSoundMem");
    return 0;
}

void cSoundManager::DeallocSoundMem(int soundMemHandle)
{
    INTERFACE_CALLED("cSoundManager::DeallocSoundMem");
}

void cSoundManager::SetSoundMemLoadLimits(int soundMemHandle)
{
    INTERFACE_CALLED("cSoundManager::SetSoundMemLoadLimits");
}

void cSoundManager::RestoreSoundMemLoadLimits()
{
    INTERFACE_CALLED("cSoundManager::RestoreSoundMemLoadLimits");
}

// --- cCameraTarget (camera/cameratarget.h): overridden by cRiderCameraTarget (all 26 slots) ----------------------

t4Vector cCameraTarget::getPosition() const
{
    INTERFACE_CALLED("cCameraTarget::getPosition");
    return kZeroVector;
}

t4Vector cCameraTarget::getRotation() const
{
    INTERFACE_CALLED("cCameraTarget::getRotation");
    return kZeroVector;
}

t4Vector cCameraTarget::getVelocity() const
{
    INTERFACE_CALLED("cCameraTarget::getVelocity");
    return kZeroVector;
}

t4Vector cCameraTarget::getFront() const
{
    INTERFACE_CALLED("cCameraTarget::getFront");
    return kZeroVector;
}

t4Vector cCameraTarget::getSide() const
{
    INTERFACE_CALLED("cCameraTarget::getSide");
    return kZeroVector;
}

t4Vector cCameraTarget::getUp() const
{
    INTERFACE_CALLED("cCameraTarget::getUp");
    return kZeroVector;
}

float cCameraTarget::getLean() const
{
    INTERFACE_CALLED("cCameraTarget::getLean");
    return 0.0f;
}

t4Vector cCameraTarget::getNormal() const
{
    INTERFACE_CALLED("cCameraTarget::getNormal");
    return kZeroVector;
}

t4Vector cCameraTarget::getLastGroundNormal() const
{
    INTERFACE_CALLED("cCameraTarget::getLastGroundNormal");
    return kZeroVector;
}

const t4Vector& cCameraTarget::getHandplantSplineTangent() const
{
    INTERFACE_CALLED("cCameraTarget::getHandplantSplineTangent");
    return kZeroVector;
}

const t4Vector& cCameraTarget::getHandplantTarget() const
{
    INTERFACE_CALLED("cCameraTarget::getHandplantTarget");
    return kZeroVector;
}

float cCameraTarget::getTotalAirTime() const
{
    INTERFACE_CALLED("cCameraTarget::getTotalAirTime");
    return 0.0f;
}

float cCameraTarget::getRemainingAirTime() const
{
    INTERFACE_CALLED("cCameraTarget::getRemainingAirTime");
    return 0.0f;
}

const t4Vector& cCameraTarget::getApexPos() const
{
    INTERFACE_CALLED("cCameraTarget::getApexPos");
    return kZeroVector;
}

float cCameraTarget::getApexTime() const
{
    INTERFACE_CALLED("cCameraTarget::getApexTime");
    return 0.0f;
}

const t4Vector& cCameraTarget::getHalfPipeNormal() const
{
    INTERFACE_CALLED("cCameraTarget::getHalfPipeNormal");
    return kZeroVector;
}

float cCameraTarget::getBoostWarp() const
{
    INTERFACE_CALLED("cCameraTarget::getBoostWarp");
    return 0.0f;
}

float cCameraTarget::getCrouch() const
{
    INTERFACE_CALLED("cCameraTarget::getCrouch");
    return 0.0f;
}

bool cCameraTarget::isAirPredictorDone() const
{
    INTERFACE_CALLED("cCameraTarget::isAirPredictorDone");
    return false;
}

eSurfaceType cCameraTarget::getSurfaceType() const
{
    INTERFACE_CALLED("cCameraTarget::getSurfaceType");
    return eST_Default;
}

float cCameraTarget::getVerticalJump() const
{
    INTERFACE_CALLED("cCameraTarget::getVerticalJump");
    return 0.0f;
}

bool cCameraTarget::didPop() const
{
    INTERFACE_CALLED("cCameraTarget::didPop");
    return false;
}

float cCameraTarget::getLandingAngle() const
{
    INTERFACE_CALLED("cCameraTarget::getLandingAngle");
    return 0.0f;
}

bool cCameraTarget::isRidingFlexRail() const
{
    INTERFACE_CALLED("cCameraTarget::isRidingFlexRail");
    return false;
}

const t4Vector& cCameraTarget::getLandingNormal() const
{
    INTERFACE_CALLED("cCameraTarget::getLandingNormal");
    return kZeroVector;
}

const t4Vector& cCameraTarget::getLandingVelocity() const
{
    INTERFACE_CALLED("cCameraTarget::getLandingVelocity");
    return kZeroVector;
}

// --- cWorldIntersectType (intersect/worldinttypes.h): overridden by cWorldLine, cWorldSphere, cWorldSphTree and
// cWorldRider. (IntersectSubPatch has a base body in retail, which the decomp defines.) ----------------------------

void cWorldIntersectType::Transform(const t4Matrix& matrix, float scale)
{
    INTERFACE_CALLED("cWorldIntersectType::Transform");
}

void cWorldIntersectType::UnTransform()
{
    INTERFACE_CALLED("cWorldIntersectType::UnTransform");
}

float cWorldIntersectType::GetIdealParam() const
{
    INTERFACE_CALLED("cWorldIntersectType::GetIdealParam");
    return 0.0f;
}

bool cWorldIntersectType::IsTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2, const t4Vector& normal,
                                   t4Vector& point, t4Vector& hitNormal, float& t) const
{
    INTERFACE_CALLED("cWorldIntersectType::IsTriInt");
    return false;
}

bool cWorldIntersectType::Is2SidedTriInt(const t4Vector& p0, const t4Vector& p1, const t4Vector& p2,
                                         const t4Vector& normal, t4Vector& point, t4Vector& hitNormal, float& t) const
{
    INTERFACE_CALLED("cWorldIntersectType::Is2SidedTriInt");
    return false;
}

int cWorldIntersectType::IsSphTreeInt(bxSphereTree* tree, tIntersectInfo* info, int max) const
{
    INTERFACE_CALLED("cWorldIntersectType::IsSphTreeInt");
    return 0;
}

int cWorldIntersectType::IsBoxInt(const t3Vector& min, const t3Vector& max, tIntersectInfo* info, int maxHits) const
{
    INTERFACE_CALLED("cWorldIntersectType::IsBoxInt");
    return 0;
}

bool cWorldIntersectType::IsInBoxTransformed(const t3Vector& min, const t3Vector& max) const
{
    INTERFACE_CALLED("cWorldIntersectType::IsInBoxTransformed");
    return false;
}

// --- cAIStateHandler (ai/ai.h): every handler defines OnGainState and OnUpdate. (OnLoseState has a base body in
// retail, which the decomp defines in inline/ai_144068.) --------------------------------------------------------

void cAIStateHandler::OnGainState(cAI& ai)
{
    INTERFACE_CALLED("cAIStateHandler::OnGainState");
}

void cAIStateHandler::OnUpdate(cAI& ai)
{
    INTERFACE_CALLED("cAIStateHandler::OnUpdate");
}

// --- cBxReplayFrame (bx/replayframe.h): cReplayFrame and cReplayFramePtr both use cReplayFramePtr's six methods ----

void cBxReplayFrame::write(const char* data, int size)
{
    INTERFACE_CALLED("cBxReplayFrame::write");
}

void cBxReplayFrame::read(char* data, int size)
{
    INTERFACE_CALLED("cBxReplayFrame::read");
}

tInstanceRecord* cBxReplayFrame::readReplayInstance()
{
    INTERFACE_CALLED("cBxReplayFrame::readReplayInstance");
    return 0;
}

tInstanceRecord* cBxReplayFrame::readReplayInstance(cInstanceNode* node)
{
    INTERFACE_CALLED("cBxReplayFrame::readReplayInstance(cInstanceNode*)");
    return 0;
}

void cBxReplayFrame::writeReplayInstance(const tInstanceRecord* record)
{
    INTERFACE_CALLED("cBxReplayFrame::writeReplayInstance");
}

void cBxReplayFrame::writeReplayInstance(cInstanceNode* node)
{
    INTERFACE_CALLED("cBxReplayFrame::writeReplayInstance(cInstanceNode*)");
}

// --- cCTBoundObj (camera/trigger/cameratriggeractions.h): overridden by the Ellipse, Box, Line and Point bounds ----

void cCTBoundObj::limitPoint(t4Vector& point)
{
    INTERFACE_CALLED("cCTBoundObj::limitPoint");
}
