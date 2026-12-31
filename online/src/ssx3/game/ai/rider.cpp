// Copied from SSX 3 (the decomp's src/ai/rider.cpp).
#include "common.h"
#include "replay/replaycache.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "ai/airpredictor.h"
#include "render/irradiance.h"
#include "eamath.h"
#include "animation/animmodel.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"
#include "ai/ridermetrix.h"
#include "visualfx/worldlightman.h"
#include "main/occlude.h"
#include "ai/rider.h"
#include "animation/mdfarchive.h"
#include "path/pathsys.h"
#include "intersect/bxnash.h"
#include "ai/dangerman.h"
#include "ai/focusbox.h"
#include "ai/riderhandler.h"
#include "intersect/overlaplist.h"
#include "intersect/riderspheretree.h"
#include "visualfx/boltonfxinterface.h"
#include "visualfx/attachedemitterfx.h"
#include "visualfx/renderstateman.h"
#include "main/sectionman.h"
#include "util/surfprop.h"
#include "intersect/worldinttypes.h"
#include "world/worldcache.h"
#include "confman/cmai.h"
#include "render/rendertoggles.h"

namespace ssx::online::ssx3::game {

// The terminal velocity table in km/h, indexed [attribute 0 or 1][surface step][boost warp step][crouch]:
// updateTerminalVelocity interpolates it. PSP name (the same 0xC0-byte table there).
// The bones that another animation is put on top of, by what it is for.
static const char kGraftFromLowerSpine[] =
    "lowerspine,middlespine,upperspine,neck,head,clavicleleft,bicepleft,biceptwistleft,forearmleft,handleft,clavicleright,"
    "bicepright,biceptwistright,forearmright,handright";
static const char kGraftReaction[] =
    "upperspine,neck,head,clavicleleft,bicepleft,biceptwistleft,forearmleft,handleft,clavicleright,bicepright,"
    "biceptwistright,forearmright,handright";
static const char kGraftFromClavicles[] = "neck,head,clavicleleft,clavicleright";

static float kTerminalVelocityTable[2][3][4][2];

// PSP name (ai/topspeed.cpp, called by cTerminalVelocityTableStaticInitializer there too).
void InitTerminalVelocityTable()
{
    for (int attrib = 0; attrib < 2; attrib++) {
        for (int surface = 0; surface < 3; surface++) {
            for (int boost = 0; boost < 4; boost++) {
                for (int crouch = 0; crouch < 2; crouch++) {
                    int attribValue = attrib == 0 ? 5 : 0;
                    int surfaceValue = surface == 0 ? 20 : (surface == 1 ? 11 : 0);
                    int boostValue = boost == 0 ? 20 : (boost == 1 ? 15 : (boost == 2 ? 10 : 0));
                    int crouchValue = crouch == 0 ? 5 : 0;
                    kTerminalVelocityTable[attrib][surface][boost][crouch] =
                        120.0f - (attribValue + surfaceValue + boostValue + crouchValue);
                }
            }
        }
    }
}

// Eases TerminalVelocity toward a value interpolated from the terminal velocity table by the speed attribute,
// the surface, the boost warp and the crouch.
void cRider::updateTerminalVelocity()
{
    float attrib = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                       ->getSpeedAttrib(AIIndex, mForcedAttribLevel) +
                   1.0f - 1.0f;
    const tSurfData* surfData = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    eMotionState state = getMotionState();
    float surfaceBlend = state == MS_Ground ? surfData->TerminalVelocity : 1.0f;
    bool positive = 0.0f < surfaceBlend;
    int surfaceStep = positive ? 1 : 0;
    float stepBlend = positive ? surfaceBlend : surfaceBlend + 1.0f;
    int boostStep = 0;
    if (BoostWarp >= 0.1f) {
        boostStep = 1;
        if (BoostWarp >= 0.4f) {
            boostStep = 3;
            if (BoostWarp < 0.8f) {
                boostStep = 2;
            }
        }
    }
    float crouch = 1.0f;
    if (state == MS_Ground) {
        crouch = Crouch.Value;
    }
    float speeds[2];
    float weight00 = (1.0f - stepBlend) * (1.0f - crouch);
    float weight01 = (1.0f - stepBlend) * crouch;
    float weight10 = stepBlend * (1.0f - crouch);
    float weight11 = stepBlend * crouch;
    for (int i = 0; i < 2; i++) {
        speeds[i] = weight00 * kTerminalVelocityTable[i][surfaceStep][boostStep][0] +
                    weight10 * kTerminalVelocityTable[i][surfaceStep + 1][boostStep][0] +
                    weight01 * kTerminalVelocityTable[i][surfaceStep][boostStep][1] +
                    weight11 * kTerminalVelocityTable[i][surfaceStep + 1][boostStep][1];
    }
    float target;
    if (state == MS_Air) {
        target = 3333.3335f;
    } else {
        target = (attrib * speeds[1] + (1.0f - attrib) * speeds[0]) * (100.0f / 3.6f);
        ConsecutiveAirFrames = 0;
        float blend = 0.9f;
        if (IsRidingFakie != IsGoofyStance && BoostWarp <= 0.0f) {
            target *= 0.98f;
        }
        if (target < TerminalVelocity) {
            blend = 0.97f;
        }
        blend = tickKeep(blend);
        target = (1.0f - blend) * target + blend * TerminalVelocity;
    }
    TerminalVelocity = target;
    if (UberState >= eUS_UltraUber && BoostWarp > 0.0f) {
        TerminalVelocity = ps2_max(mMinUltraBoostVelocity, TerminalVelocity);
    }
    TerminalVelocity = port_speed_limit(TerminalVelocity); // PORT: the Cheats page's uncapped speed
}

cRider::cRider()
{
    unsigned int none = 0xFFFFFFFF;
    AIIndex = -1;
    ViewIndex = -1;
    SafeRenderTick = -1;
    SectionID = kSECTION_SKY_F;
    LoadingState = RIDER_LOAD_INIT;
    RenderRider = true;
    Human = false;
    Actor = false;
    Local = true;
    RiderAnim = 0;
    AnimModel = 0;
    SphereTree = 0;
    InTunnel = false;
    PatchRID = none;
    PatchUV = t2Vector::Zero;
    TrackPathIntersect = new tPathIntersectInfo;
    AIPathIntersect = new tPathIntersectInfo;
    OverlapList = new cOverlapList(SSXApp->getGame()->getNash());
    Unknown88C = new cAttachedEmitterFX(this);
    BoltOnFX = new cBoltOnFXInterface(this, Unknown88C);
    LineHint = new tIntHint;
    WallHint = new tIntHint;
    FocusBox = 0;
    DangerLevel = 0;
    mPlayingNIS = false;
    mHasTriggeredSpeechEvents = false;
    mHiddenNIS = false;
    mScriptCurrPosOffset.clear();
    mScriptCurrRotX = 0.0f;
    mScriptCurrRotY = 0.0f;
    mScriptCurrRotZ = 0.0f;
    mNISShowBoardVisualFX = false;
    mOnGroundNIS = true;
    mLastSpeed = 0.0f;
    for (int i = 3; i >= 0; i--) {
        mSoundHandles[i] = -1;
    }
    TestSurfaceType = -1;
    ShadowDrawn = 0;
    mIsRiderOnScreen = false;
    mUpdateMinAnimOnly = false;
    mWipeoutSlideHandle = -1;
    mWipeoutTumbleHandle = -1;
    mPortLandHandle = -1;
    cAudioInterface::bxAudio()->RiderCreated(this);
    mInitialBoostPower = 0.0f;
    mBoostMode = kBOOST_Normal;
    mWipeoutRecoveryMode = kWRM_Normal;
    mAllowedBoostPowerSources = 0x1F;
    UbersAllowed = 3;
    mAllowNaturalAir = 1;
    mMinUltraBoostVelocity = 4000.0f;
    mUltraTightTurningRate = 0.18f;
    mUltraBoostAccelerationRate = 0.015f;
    mLaunchDelaySecs = 0;
    mForcedAttribLevel = 0;
}

cRider::~cRider()
{
    cAudioInterface::bxAudio()->RiderDeleted(this);
    delete RiderAnim;
    delete AnimModel;
    delete SphereTree;
    delete TrackPathIntersect;
    delete AIPathIntersect;
    delete AirPredictor;
    if (FocusBox) {
        SSXApp->getGame()->getAI()->FocusMan->removebox(FocusBox);
    }
    delete FocusBox;
    delete RiderMetrix;
    delete OverlapList;
    delete WallHint;
    delete LineHint;
    delete BoltOnFX;
    delete Unknown88C;
}

void cRider::addFocusBox()
{
    FocusBox = new cFocusBox;
    SSXApp->getGame()->getAI()->FocusMan->addbox(FocusBox);
}

void cRider::addRiderMetrix()
{
    RiderMetrix = new cRiderMetrix;
    RiderMetrix->linkToRider(this);
}

// The inverse rotation, copied then negated (the PS2 build's form of PSP tquat::invert here).
static inline tquat invertRotation(const tquat& q)
{
    tquat result;
    result.w = q.w;
    result.x = q.x;
    result.y = q.y;
    result.z = q.z;
    result.x = -result.x;
    result.y = -result.y;
    result.z = -result.z;
    return result;
}

// The inverse pose (PSP tPose::invert) with the rotation from invertRotation.
static inline tPose invertPose(const tPose& pose)
{
    tPose result;
    result.Q = invertRotation(static_cast<const tquat&>(pose.Q));
    result.P = -static_cast<const tquat&>(result.Q).xform(pose.P - t4Vector::Origin) + t4Vector::Origin;
    return result;
}

// Sets up a rider whose model is compiled: finds the bones, sets the graft masks and scale, poses the rider to take the
// board-relative feet and look references, and builds the sphere tree.
// ONLINE: the last steps of the game's loadRider; the model is made outside (the files are read there).
void cRider::loadRider(cAnimModel* model)
{
    {
        AirPredictor = new cAirPredictor;
        AnimModel = model;
        Unknown88C->setAnimModel(AnimModel);
        AnimModel->disablePart(5, -1);
        AnimModel->disablePart(6, -1);
        AnimModel->disablePart(8, -1);
        AnimModel->disablePart(9, -1);
        AnimModel->disablePart(11, -1);
        AnimModel->addAnimMinPart(0);
        AnimModel->addAnimMinPart(1);
        RiderAnim = new cRiderAnim;
        RiderAnim->linkToRider(this);
        BoardRootSkelIndex = AnimModel->getBoneSkelIndex(1, "board_rootg");
        BoardChildSkelIndex = AnimModel->getBoneSkelIndex(1, "board_childg");
        HipSkelIndex = AnimModel->getBoneSkelIndex(0, "hips");
        HeadSkelIndex = AnimModel->getBoneSkelIndex(0, "head");
        MidSpineSkelIndex = AnimModel->getBoneSkelIndex(0, "middlespine");
        LHandSkelIndex = AnimModel->getBoneSkelIndex(0, "handleft");
        LForearmSkelIndex = AnimModel->getBoneSkelIndex(0, "forearmleft");
        RHandSkelIndex = AnimModel->getBoneSkelIndex(0, "handright");
        RForearmSkelIndex = AnimModel->getBoneSkelIndex(0, "forearmright");
        RightLeg.ThighSkelIndex = AnimModel->getBoneSkelIndex(0, "thighright");
        RightLeg.CalfSkelIndex = AnimModel->getBoneSkelIndex(0, "shinright");
        RightLeg.FootSkelIndex = AnimModel->getBoneSkelIndex(0, "footright");
        LeftLeg.ThighSkelIndex = AnimModel->getBoneSkelIndex(0, "thighleft");
        LeftLeg.CalfSkelIndex = AnimModel->getBoneSkelIndex(0, "shinleft");
        LeftLeg.FootSkelIndex = AnimModel->getBoneSkelIndex(0, "footleft");
        GraftFromLowerSpine = AnimModel->getGraftMask(0, kGraftFromLowerSpine);
        ReactionGraftingMask = AnimModel->getGraftMask(0, kGraftReaction);
        GraftFromClavicles = AnimModel->getGraftMask(0, kGraftFromClavicles);
        uint64_t morph = AnimModel->getGraftMask(7, "morph");
        GraftFromLowerSpine |= morph;
        ReactionGraftingMask |= morph;
        switch (cBELibrary::getCharacterID(AIIndex)) {
        case 0:
            mAnimFilter = 1;
            break;
        case 1:
            mAnimFilter = 4;
            break;
        case 2:
            mAnimFilter = 0x20;
            break;
        case 3:
            mAnimFilter = 2;
            break;
        case 4:
            mAnimFilter = 8;
            break;
        case 5:
            mAnimFilter = 0x100;
            break;
        case 6:
            mAnimFilter = 0x200;
            break;
        case 7:
            mAnimFilter = 0x80;
            break;
        case 8:
            mAnimFilter = 0x10;
            break;
        case 9:
            mAnimFilter = 0x40;
            break;
        default:
            mAnimFilter = 0xFFFFFFFF;
            break;
        }
        float scale =
            static_cast<cBECharacterInterface*>(cBE::getBE()->getInterface(kInt_Character))->getScale(AIIndex);
        AnimModel->setScale(scale * SSXApp->Modifiers.RiderSize, scale * SSXApp->Modifiers.RiderSize); // PORT: the Cheats page's size
                RiderAnim->play(kAID_CruiseFwd, false, -1.0f);
        RiderAnim->setupAnimation(false);
        // Pose the rider in the identity root pose to take the feet relative to the board and the look
        // references, riding forwards and then (turned round and flipped) fakie.
        tPose poses[2];
        poses[0] = tPose::Identity;
        poses[1] = tPose::Identity;
        bool active = false;
        AnimModel->transform(poses);
        tPose rightFoot = AnimModel->getSkelPose()[RightLeg.FootSkelIndex];
        tPose leftFoot = AnimModel->getSkelPose()[LeftLeg.FootSkelIndex];
        tPose board = invertPose(AnimModel->getSkelPose()[BoardChildSkelIndex]);
        {
            tRelAnimRef& head = HeadRelAnim;
            RightLeg.BoardRelativePose = board * rightFoot;
            LeftLeg.BoardRelativePose = board * leftFoot;
            head.RefQ = invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[HeadSkelIndex].Q));
            TorsoRelAnim.RefQ =
                invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[MidSpineSkelIndex].Q));
            LegsRelAnim.RefQ = invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[HipSkelIndex].Q));
            RiderAnim->reset();
            RiderAnim->setHeadingOffset(3.14159265f);
            RiderAnim->setIsFlipped(true);
            RiderAnim->play(kAID_CruiseFwd, false, -1.0f);
            RiderAnim->setupAnimation(false);
            AnimModel->transform(poses);
            head.FakieRefQ = invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[HeadSkelIndex].Q));
            TorsoRelAnim.FakieRefQ =
                invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[MidSpineSkelIndex].Q));
            LegsRelAnim.FakieRefQ = invertRotation(static_cast<const tquat&>(AnimModel->getSkelPose()[HipSkelIndex].Q));
            if (AnimModel->isPartEnabled(15, 0) || AnimModel->isPartEnabled(16, 0) ||
                AnimModel->isPartEnabled(17, 0) || AnimModel->isPartEnabled(19, 0) ||
                AnimModel->isPartEnabled(20, 0) || AnimModel->isPartEnabled(21, 0) ||
                AnimModel->isPartEnabled(22, 0) || AnimModel->isPartEnabled(23, 0) ||
                AnimModel->isPartEnabled(24, 0) || AnimModel->isPartEnabled(25, 0) ||
                AnimModel->isPartEnabled(26, 0) || AnimModel->isPartEnabled(27, 0) ||
                AnimModel->isPartEnabled(28, 0) || AnimModel->isPartEnabled(29, 0)) {
                active = true;
            }
            head.IsActive = active;
            TorsoRelAnim.IsActive = AnimModel->isPartEnabled(30, 0) || AnimModel->isPartEnabled(31, 0) ||
                                    AnimModel->isPartEnabled(32, 0) || AnimModel->isPartEnabled(34, 0);
            LegsRelAnim.IsActive = AnimModel->isPartEnabled(36, 0) || AnimModel->isPartEnabled(38, 0) ||
                                   AnimModel->isPartEnabled(39, 0) || AnimModel->isPartEnabled(42, 0);
        }
        updateBoundBox(0);
        OverlapList->geteverything(BoundBox);
        int bones[10];
        float radii[10];
        bones[0] = AnimModel->getBoneSkelIndex(0, "lowerspine");
        radii[0] = 25.0f;
        bones[1] = AnimModel->getBoneSkelIndex(0, "head");
        radii[1] = 20.0f;
        bones[2] = AnimModel->getBoneSkelIndex(0, "bicepleft");
        radii[2] = 15.0f;
        bones[3] = AnimModel->getBoneSkelIndex(0, "forearmleft");
        radii[3] = 15.0f;
        bones[4] = AnimModel->getBoneSkelIndex(0, "bicepright");
        radii[4] = 15.0f;
        bones[5] = AnimModel->getBoneSkelIndex(0, "forearmright");
        radii[5] = 15.0f;
        bones[6] = AnimModel->getBoneSkelIndex(0, "thighleft");
        radii[6] = 25.0f;
        bones[7] = AnimModel->getBoneSkelIndex(0, "shinleft");
        radii[7] = 20.0f;
        bones[8] = AnimModel->getBoneSkelIndex(0, "thighright");
        radii[8] = 25.0f;
        bones[9] = AnimModel->getBoneSkelIndex(0, "shinright");
        radii[9] = 20.0f;
        SphereTree = new cRiderSphereTree;
        SphereTree->Init(AnimModel->getSkelPose(), 10, bones, radii, bones[0], scale * 92.0f);
        LoadingState = RIDER_LOADED;
    }
}

// Resets a loaded rider for a new run and puts it at its start: at the drop-off point and already in the air
// for a first world-circuit run on the backcountry location, on a start point for the free-riding game modes,
// else in the start gate.
void cRider::initAlways()
{
    if (LoadingState != RIDER_LOADED) {
        return;
    }
    RiderHandler->MotionState = MS_Static;
    RiderHandler->ControlState = CS_Void;
    LoCheckOffset = 0.0f;
    HiCheckOffset = 0.0f;
    CheckID = -1;
    RiderMetrix->reset();
    RiderAnim->reset();
    IsGoofyStance =
        static_cast<cBECharacterInterface*>(cBE::getBE()->getInterface(kInt_Character))->getIsGoofyFoot(AIIndex);
    initPath(true);
    cBENewRaceInterface* newRace = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer))->isFirstTimeWC(AIIndex) &&
        newRace->getGamePath() == kGAMEPATH_WORLDCIRCUIT && newRace->getLocation()->locationID == kLOCATION_ABC1 && newRace->getGameMode() == kGAMEMODE_FREERIDE) {
        putAtDropOffBC();
        setMotionState(MS_Air);
        setControlState(CS_NaturalAir);
        RiderMetrix->evTakeoff(false, false);
    } else if (newRace->getGameMode() == kGAMEMODE_FREERIDE || newRace->getGameMode() == kGAMEMODE_TIMECHALLENGE || newRace->getGameMode() == kGAMEMODE_PNTSCHALLENGE) {
        switch (newRace->getLocation()->locationID) {
        case kLOCATION_HUB_A:
        case kLOCATION_HUB_B:
        case kLOCATION_HUB_C:
        case kLOCATION_HUB_D:
        case kLOCATION_HUB_E:
            putAtStartpoint(0, kPATH_START_Session);
            cleanupAfterPutAt(false);
            break;
        case kLOCATION_ABC1:
        case kLOCATION_DBC2:
        case kLOCATION_EBC3:
            putAtStartpoint(AIIndex, kPATH_START_Default);
            cleanupAfterPutAt(false);
            break;
        default:
            setMotionState(MS_Static); // ONLINE: a freeride from a course begins at its gate, not where a session does
            setControlState(CS_Gate);
            break;
        }
    } else {
        setMotionState(MS_Static);
        setControlState(CS_Gate);
    }
    if (newRace->getGamePath() != kGAMEPATH_WORLDCIRCUIT) {
        initBoost();
    }
    PostFinishSec = -1.0f;
    InTunnel = false;
    UberStateSec = 0.0f;
    UberState = eUS_None;
    DidNotFinish = false;
    StartTick = SSXApp->getGame()->getAI()->AITick;
    FinishTick = 0;
    PenaltyTick = 0;
    NumPathEventsCur = 0;
    SpeedBoostSec = 0.0f;
    TrickBoostSec = 0.0f;
    ConsecutiveAirFrames = 0;
    vibrationReset();
    RiderHandler->resetRiderFX();
    VerticalJump = 0.0f;
    DidPop = false;
    RidingFlexRail = false;
    PissedOff = false;
    LastPunchTick = 0;
    PissedAIIndex = -1;
    ShouldCelebrateAtFinish = 1;
    cancelRiderTransitions();
    DangerLevel = 0;
}

bool cRider::isLoaded()
{
    // The PSP build tests the same state twice, so this is how the source read.
    if (LoadingState == RIDER_LOADED) {
        return true;
    }
    return LoadingState == RIDER_LOADED;
}

// Flags rider aiIndex's 0x18-byte record at gRadarRiderInfo. Unnamed; see docs/unnamed_symbols.md.

static const float kPutAtLineBot = -7000.0f;
static const float kPutAtLineTop = 200.0f;
static const float kPutAtIdealParam = (7000.0f + 50.0f) / (7000.0f + 200.0f);

// Places the rider at pos (height above the ground under it, or exactly at pos when height is negative) facing
// desFront, and resets its motion values and animation.
void cRider::putAt(const t4Vector& pos, const t4Vector& desFront, float height, tAIAnimID initAnim)
{
    LineHint->Clear();
    WallHint->Clear();

    t4Vector ipos = pos;
    t4Vector inorm = t4Vector::ZAxis;
    float heading = EA::Math::fATan2(desFront.y, desFront.x);
    IntersectRIDList[0] = tResourceID::Invalid();

    if (height >= 0.0f) {
        t4Vector p0 = pos + kPutAtLineBot * t4Vector::ZAxis;
        t4Vector p1 = pos + kPutAtLineTop * t4Vector::ZAxis;
        tIntersectInfo ti;
        cWorldLine w(p0, p1, kPutAtIdealParam, kIntPrecision_High);
        float param = SSXApp->getGame()->getNash()->terrainIntersect(w, ti, 0);
        if (param >= 0.0f) {
            ipos = ti.Ipos;
            inorm = ti.Inorm;
        }
        ipos += height * t4Vector::ZAxis;
    }

    Orientation.P = ipos;
    {
        // The heading rotation about z (the PSP calls tquat::setrotation; this unrolled form, w first, is what
        // gives retail's register and store order).
        float s, c;
        EA::Math::fSinCos((heading - EA::Math::kPi / 2.0f) * 0.5f, s, c);
        const t4Vector& axis = t4Vector::ZAxis;
        tQuaternion q;
        q.w = c;
        q.y = s * axis.y;
        q.x = s * axis.x;
        q.z = s * axis.z;
        Orientation.Q = q;
    }
    UseBoardOrientation = false;

    t4Vector axis = t4Vector::ZAxis % inorm;
    float sinangle = ~axis;
    if (sinangle > 0.001f) {
        axis /= sinangle;
        float angle = EA::Math::fASin(ps2_min(sinangle, 1.0f));
        tquat rot;
        rot.setrotation(axis, angle);
        Orientation.Q = rot * Orientation.Q;
    }
    updateOrientationImplicit();

    GroundNormal = inorm;
    GroundVelocity = t4Vector::Zero;
    SlipDir = !(getFront() - (getFront() * GroundNormal) * GroundNormal);
    DigDir = GroundNormal % SlipDir;
    Velocity = t4Vector::Zero;
    SurfaceType = eST_Default;
    SnowOffset = 0.0f;
    SurfacePos = Orientation.P;
    LastImpactNormal = t4Vector::Zero;
    NormalDivergence = 0.0f;
    AirBounceyFactor = 0.0f;
    Lean.Set(0.0f);
    AnimLean.Set(0.0f);
    TiltBwd.Set(0.0f);
    Brake.Set(0.0f);
    Crouch.Set(0.0f);
    RailBalance.Set(0.0f);
    AnimRailBalance.Set(0.0f);
    HandplantBalance.Set(0.0f);
    HandplantTilt.Set(0.0f);
    RailBoardTolScale.Set(1.0f);
    BoardPressInto.Set(0.0f);
    BoardPressBal.Set(0.0f);
    BoardPressPivot.Set(0.0f);
    AirAdjRotFB.Set(0.0f);
    AirAdjRotLR.Set(0.0f);
    PrewindSpin.Set(0.0f);
    PrewindFlip.Set(0.0f);
    BoardAlign.Set(0.0f);
    KneeOffset.Set(0.0f);
    SpinAngVel = 0.0f;
    FlipAngVel = 0.0f;
    BoostWarp = 0.0f;
    TimeWarp = 1.0f;
    LegIK = 1.0f;
    ChatterMag = 0.0f;
    RailslideMode = kRSM_None;
    HandplantMode = kHM_None;
    PressMode = kPM_None;
    PunchVect = t4Vector::Zero;
    PunchStrength = 0.0f;
    ReactionEventType = kREACT_None;
    ReactionEventTick = -1;
    ProximityActionDelay = 0.0f;
    IsRidingFakie = IsGoofyStance;

    RiderAnim->reset();
    RiderAnim->setIsFlipped(IsRidingFakie);
    RiderAnim->setHeadingOffset(IsRidingFakie ? EA::Math::kPi : 0.0f);
    RiderAnim->play(initAnim, false, -1.0f);
    RiderAnim->setupAnimation(false);
    updateAnimation(1.0f);
    updateSkeleton();
    AnimModel->buildSkelMatrices();
    updateBoundBox(0);
    OverlapList->geteverything(BoundBox);
    vibrationReset();

    if (ViewIndex >= 0) { // ONLINE: up to four views
        cGameViewMan* viewMan = SSXApp->getGame()->getViewMan();
        if (viewMan != 0) {
            viewMan->getView(ViewIndex)->getChaseController()->snapCurrent();
        }
    }
}

// Puts the rider at its session (drop-off) start point, moved out sideways by the start gate offset, already
// moving. The speed is about 108 km/h in cm/s; no natural expression gives retail's bits.
void cRider::putAtDropOffBC()
{
    tPathStartpoint* start = SSXApp->Paths->getStartpoint(kPATH_START_Session, AIIndex);
    t4Vector direction;
    direction.x = start->Dir.x;
    direction.y = start->Dir.y;
    direction.z = start->Dir.z;
    direction.w = 0.0f;
    t4Vector position;
    position.x = start->Pos.x;
    position.y = start->Pos.y;
    position.z = start->Pos.z;
    position.w = 1.0f;
    position += direction * getStartGateHorizOffset();
    putAt(position, direction, cfm_sav::AI_PathFollowing_kFirstTimeWCDropHeight, kAID_AirCycle);
}

// Puts the rider on a path start point, facing along it, and resets its state.
void cRider::putAtStartpoint(int index, tPathStartType type)
{
    tPathStartpoint* start = SSXApp->Paths->getStartpoint(type, index);
    t4Vector position(start->Pos.x, start->Pos.y, start->Pos.z, 1.0f);
    t4Vector direction(start->Dir.x, start->Dir.y, start->Dir.z, 1.0f);
    RiderMetrix->evReset(true);
    setControlState(CS_Cruise);
    setMotionState(MS_Ground);
    putAt(position, direction, 0.0f, kAID_CruiseFwd);
}

// Starts the rider moving forward at 30 km/h after a putAt and resets the world scripts; on a reset it also
// snaps the first view's camera.
void cRider::cleanupAfterPutAt(bool reset)
{
    t4Vector front = Transform.getYAxis();
    RiderAnim->getCurrentAnimSequence(kSEQR_Body)->TimeScale = 0.0f;
    Velocity = front * (30.0f * (100.0f / 3.6f));
    Velocity.z = 0.0f;
    RiderHandler->resetRiderFX();
    if (reset && SSXApp->Game->ViewMan) { // ONLINE: there may be no camera, or several
        for (unsigned int view = 0; view < SSXApp->Game->ViewMan->getNumView(); view++) {
            SSXApp->Game->ViewMan->getView(view)->Controller->snap(getAIIndex());
        }
    }
    cWScriptMan::TheWScriptMan->eventReset();
}

// Puts the rider beside an instance, each at a place of their own, going on as fast as they came (Metro-City's phone
// boxes).
void cRider::transport(const t4Matrix& mat)
{
    if (Elsewhere && !Given) { // ONLINE: their own machine puts them there
        return;
    }
    t4Vector position = mat.getOffset();
    t4Vector offset(0.0f, 0.0f, 0.0f, 0.0f);
    if (AIIndex == 0) {
        offset = t4Vector(2.0f, 0.0f, 0.0f, 0.0f);
    } else if (AIIndex == 1) {
        offset = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
    } else if (AIIndex == 2) {
        offset = t4Vector(2.0f, -2.0f, 0.0f, 0.0f);
    } else if (AIIndex == 3) {
        offset = t4Vector(2.0f, 2.0f, 0.0f, 0.0f);
    } else if (AIIndex == 4) {
        offset = t4Vector(1.0f, -2.0f, 0.0f, 0.0f);
    } else if (AIIndex == 5) {
        offset = t4Vector(2.0f, 1.0f, 0.0f, 0.0f);
    }
    offset = (mat * offset) * 100.0f;
    position += offset;
    t4Vector direction = mat * t4Vector::XAxis;
    if (Given) { // ONLINE
        Given->push_back({ tGiven::kGiven_Transport, AIIndex, 0, 0.0f, direction, position });
        return;
    }
    RiderMetrix->evReset(true);
    setMotionState(MS_Ground);
    setControlState(CS_Cruise);
    cancelRiderTransitions();
    if (SSXApp->Game->ViewMan) { // ONLINE: there may be no camera, or several
        for (unsigned int view = 0; view < SSXApp->Game->ViewMan->getNumView(); view++) {
            SSXApp->Game->ViewMan->getView(view)->Controller->snap(getAIIndex());
        }
    }
    float speed = ~Velocity;
    putAt(position, direction, 0.0f, kAID_CruiseFwd);
    Velocity = getFront() * speed;
    RiderHandler->resetRiderFX();
    Unknown88C->func_002F1A00();
}

// Turns the rider angle radians about axis.
void cRider::rotateOrientation(const t4Vector& axis, float angle)
{
    float sine;
    float cosine;
    EA::Math::fSinCos(angle * 0.5f, sine, cosine);
    Orientation.Q = tQuaternion(cosine, sine * axis.x, sine * axis.y, sine * axis.z) * Orientation.Q;
    updateOrientationImplicit();
}

// Renormalises the rotation and rebuilds the transform from the orientation.
void cRider::updateOrientationImplicit()
{
    reinterpret_cast<tquat&>(Orientation.Q).normalize();
    Orientation.matrix(Transform);
}

// Rebuilds BoundBox around the eight corners of a 300 x 200 x 300 box about the position (the rider's own by
// default), aligned to the rider's axes, and centres BoundSphere there.
void cRider::updateBoundBox(t4Vector* pos)
{
    t4Vector up = getUp();
    t4Vector side = Transform.getXAxis(); // the inline getSide (cRider::getSide has an out-of-line copy)
    t4Vector front = getFront();
    float length = 150.0f;
    float width = 100.0f;
    if (!pos) {
        pos = &Orientation.P;
    }

    BoundBox.MinPoint = BoundBox.MaxPoint = *pos;
    BoundBox.add(*pos + front * length + side * width + up * 250.0f);
    BoundBox.add(*pos + front * length + side * width - up * 50.0f);
    BoundBox.add(*pos + front * length - side * width + up * 250.0f);
    BoundBox.add(*pos + front * length - side * width - up * 50.0f);
    BoundBox.add(*pos - front * length + side * width + up * 250.0f);
    BoundBox.add(*pos - front * length + side * width - up * 50.0f);
    BoundBox.add(*pos - front * length - side * width + up * 250.0f);
    BoundBox.add(*pos - front * length - side * width - up * 50.0f);

    BoundSphere = *pos;
    BoundSphere.w = 250.0f;
}

void cRider::updateAnimation(float timeWarp)
{
    RiderAnim->updateAnimation(timeWarp, mUpdateMinAnimOnly);
    RiderAnim->expireAnimation();
}

// Poses the skeleton: the rider (spun and leaned), the knee offset, the board (its own orientation when set,
// aligned to the ground and shaken by chatter), then leg IK to the board, and the rider root matrix.
void cRider::updateSkeleton()
{
    tPose pose = Orientation;
    if (getControlState() == CS_Spin) {
        RiderHandler->applyFlipSpinAngle(pose);
    }
    doLeanPoseAdjust(pose);
    tPose poses[2];
    poses[1] = pose;
    poses[0] = pose;
    if (getControlState() != CS_Void && KneeOffset.Value != 0.0f) {
        poses[0].translate(t4Vector::ZAxis * KneeOffset.Value);
    }
    if (UseBoardOrientation) {
        AnimModel->BoneOffset[BoardRootSkelIndex] = t4Vector::Origin;
        static_cast<t4Vector*>(AnimModel->BoneQuaternion)[BoardRootSkelIndex] = tquat::Identity;
        AnimModel->BoneOffset[BoardChildSkelIndex] = t4Vector::Origin;
        static_cast<t4Vector*>(AnimModel->BoneQuaternion)[BoardChildSkelIndex] = tquat::Identity;
        poses[1] = BoardOrientation;
    }
    AnimModel->transform(poses);
    if (BoardAlign.Value != 0.0f) {
        tPose* board = &AnimModel->getSkelPose()[BoardRootSkelIndex];
        t4Vector boardSide = static_cast<const tquat&>(board->Q).getXAxis();
        t4Vector axis = DampGroundNormal % boardSide;
        float sine = ~axis;
        if (sine > 1e-8f) {
            axis /= sine;
            sine = ps2_min(sine, 1.0f); // min.s: EA::Math::fMin schedules differently
            tquat turn;
            if (DampGroundNormal * boardSide < 0.0f) {
                tquat q;
                q.setAxisAngle(axis, (EA::Math::fASin(sine) - EA::Math::kPi / 2.0f) * BoardAlign.Value);
                turn = q;
            } else {
                tquat q;
                q.setAxisAngle(axis, (EA::Math::kPi / 2.0f - EA::Math::fASin(sine)) * BoardAlign.Value);
                turn = q;
            }
            board->Q = turn * board->Q;
        }
        if (ChatterMag > 0.0f) {
            board->P += GroundNormal * ChatterMag * BoardAlign.Value;
        }
        tPose child;
        child.P = AnimModel->getBoneOffset(BoardChildSkelIndex);
        child.Q = AnimModel->getBoneQuaternion(BoardChildSkelIndex);
        tPose* skel = &AnimModel->getSkelPose()[BoardChildSkelIndex];
        *skel = *board * child;
    }
    if (getControlState() != CS_Void && LegIK != 0.0f) {
        tPose* boardChild = &AnimModel->getSkelPose()[BoardChildSkelIndex];
        doLegIK(RightLeg, *boardChild * RightLeg.BoardRelativePose, LegIK);
        doLegIK(LeftLeg, *boardChild * LeftLeg.BoardRelativePose, LegIK);
    }
    pose.matrix(RiderRoot);
    updateCollideInfo();
}

// Two-bone leg IK: blends the foot toward target, bends the knee so the thigh and calf span the hip to foot
// distance, turns the thigh so the leg reaches the foot, then rebuilds the calf pose. The PSP build's asserts
// on the quaternions' w are compiled out.
void cRider::doLegIK(tLegInfo& leg, const tPose& target, float blend)
{
    tPose* foot = &AnimModel->getSkelPose()[leg.FootSkelIndex];
    if (blend == 1.0f) {
        *foot = target;
    } else {
        foot->P = foot->P + (target.P - foot->P) * blend;
        foot->Q = static_cast<const tquat&>(foot->Q).slerp(blend, static_cast<const tquat&>(target.Q));
    }
    tPose* poses = AnimModel->getSkelPose();
    float thighLength = AnimModel->getBoneOffset(leg.CalfSkelIndex).x;
    tPose* calf = &poses[leg.CalfSkelIndex];
    float calfLength = AnimModel->getBoneOffset(leg.FootSkelIndex).x;
    tPose* thigh = &poses[leg.ThighSkelIndex];
    t4Vector toFoot = foot->P - thigh->P;
    float cosKnee = ((toFoot * toFoot - thighLength * thighLength - calfLength * calfLength) * 0.5f) /
                    (thighLength * calfLength);
    float kneeAngle = EA::Math::fASin(bracket(-1.0f, cosKnee, 1.0f)) - EA::Math::kPi / 2.0f;
    tPose knee;
    knee.P = t4Vector(thighLength, 0.0f, 0.0f, 1.0f);
    static_cast<tquat&>(knee.Q).setrotation(t4Vector::ZAxis, kneeAngle);
    // The calf's end in the bent knee's frame.
    tPose kneeWorld = *thigh * knee;
    t4Vector toKneeFoot = kneeWorld.xform(t4Vector(calfLength, 0.0f, 0.0f, 1.0f)) - thigh->P;
    t4Vector axis = !toKneeFoot % !toFoot;
    float sine = ~axis;
    if (sine > 0.00001f) {
        axis /= sine;
        tquat turn;
        turn.setrotation(axis, EA::Math::fASin(sine));
        thigh->Q = turn * thigh->Q;
    }
    *calf = *thigh * knee;
}

// Tilts and leans the root pose about the board's root bone, tips it for a handplant, and shifts it sideways
// into the lean.
void cRider::doLeanPoseAdjust(tPose& root)
{
    float tiltFactor = EA::Math::fAbs(TiltBwd.Value) - EA::Math::fAbs(Brake.Value) * 2.0f;
    if (tiltFactor < 0.0f) {
        tiltFactor = 0.0f;
    } else if (TiltBwd.Value < 0.0f) {
        tiltFactor = -tiltFactor;
    }
    float leanFactor = EA::Math::fAbs(Lean.Value) - EA::Math::fAbs(Brake.Value) * 2.0f;
    if (leanFactor < 0.0f) {
        leanFactor = 0.0f;
    } else if (Lean.Value < 0.0f) {
        leanFactor = -leanFactor;
    }
    if (leanFactor != 0.0f || tiltFactor != 0.0f) {
        float kMaxLeanAngle = deg2rad(45.0f);
        float kMaxTiltAngle = deg2rad(30.0f);
        t4Vector center = AnimModel->getBoneOffset(BoardRootSkelIndex) - t4Vector::Origin;
        root.translate(center);
        root.rotate(t4Vector::XAxis, kMaxTiltAngle * tiltFactor);
        root.rotate(t4Vector::YAxis, kMaxLeanAngle * leanFactor);
        root.translate(-center);
    }
    if (HandplantTilt.Value != 0.0f) {
        float kMaxTiltAngle = deg2rad(45.0f);
        root.rotate(t4Vector::XAxis, kMaxTiltAngle * HandplantTilt.Value);
    }
    root.P += (AnimModel->getLengthScale() * (45.0f * Lean.Value)) * DigDir;
}

void cRider::setMotionState(eMotionState state)
{
    RiderHandler->_setMotionState(state);
}

eMotionState cRider::getMotionState() const
{
    return RiderHandler->_getMotionState();
}

const char* cRider::getMotionStateName() const
{
    return RiderHandler->_getMotionStateName();
}

void cRider::setControlState(eControlState state)
{
    RiderHandler->_setControlState(state);
}

eControlState cRider::getControlState() const
{
    return RiderHandler->_getControlState();
}

const char* cRider::getControlStateName() const
{
    return RiderHandler->_getControlStateName();
}

void cRider::getControlCmd(tControlCmd& cmd)
{
    RiderHandler->getControlCmd(cmd);
}

t4Vector cRider::getHipPosition() const
{
    return AnimModel->getSkelPose()[HipSkelIndex].P;
}

t4Vector cRider::getHeadPosition() const
{
    return AnimModel->getSkelPose()[HeadSkelIndex].P;
}

// The rider's weight, scaled up by its collision toughness and by the boost warp.
float cRider::getMass() const
{
    int weight = static_cast<cBECharacterInterface*>(cBE::getBE()->getInterface(kInt_Character))->getWeight(AIIndex);
    float collision = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                          ->getCollisionAttrib(AIIndex, mForcedAttribLevel);
    return weight * (collision * 1.5003352f + 1.0f) * (BoostWarp * 10.0f + 1.0f);
}

// The PSP build reads the scale from a tweak variable; here it is a constant.
float cRider::getGrabAnimSpeedScale() const
{
    cBEStatInterface* stat = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat));
    return stat->getTrickAttrib(AIIndex, mForcedAttribLevel) * 0.29988325f + 1.0f;
}

// Moves TimeWarp toward the target by at most 1/1200 per call.
void cRider::updateTimeWarp(float target)
{
    const float step = tickStep(0.00083333341f);
    if (target + step < TimeWarp) {
        target = TimeWarp - step;
    } else if (TimeWarp < target - step) {
        target = TimeWarp + step;
    }
    TimeWarp = target;
}

// Moves cur towards zero by at most rate. The PSP calls rateslide(cur, 0.0f, rate) here, but retail has no
// 0 + rate: it compares rate with cur and negates it, so the PS2 used a form without the target.
inline float rateslide(float cur, float rate)
{
    float result;
    if (rate < cur) {
        result = cur - rate;
    } else if (cur < -rate) {
        result = cur + rate;
    } else {
        result = 0.0f;
    }
    return result;
}

// Runs down the boost and uber timers and drains the boost power bar in the draining boost modes.
void cRider::updateBoost()
{
    float step = TimeWarp * TICK_DT;
    SpeedBoostSec = rateslide(SpeedBoostSec, step);
    if (TrickBoostSec > TICK_DT || getMotionState() != MS_Air) {
        TrickBoostSec = rateslide(TrickBoostSec, step);
    }
    isComputer(); // the result is unused
    if ((getMotionState() == MS_Air || getControlState() == CS_UberGrind) &&
        UberStateSec > 0.0f && UberStateSec <= TICK_DT) {
        UberStateSec = TICK_DT;
    } else if (UberStateSec > 0.0f) {
        UberStateSec = rateslide(UberStateSec, step);
        if (UberStateSec == 0.0f) {
            flagEventReaction(kREACT_UberOff, 0.0f);
        }
    }
    if (UberState == eUS_SuperUberMax) {
        BoostPowerBar = 1.0f;
        if (UberStateSec == 0.0f) {
            UberState = eUS_SuperUberCapable;
            UberStateSec = 20.0f;
        }
    } else {
        switch (mBoostMode) {
        case kBOOST_Unlimited: // kBOOST_Unlimited
            BoostPowerBar = 1.0f;
            break;
        case kBOOST_Normal:
            if (getControlState() != CS_Gate) {
                BoostPowerBar = rateslide(BoostPowerBar, step * 0.005f);
            }
            break;
        case kBOOST_ExtraLeaky:
            if (getControlState() != CS_Gate) {
                BoostPowerBar = rateslide(BoostPowerBar, step * cfm_sav::AI_BoostPowerBar_kBoostPowerBarDecayLeaky);
            }
            break;
        }
    }
}

// PS2 only: sets the speed of the head, torso and legs "relative 2nd" animations from the rider's speed over
// the ground, then (every sixth AI tick, staggered by AIIndex) picks each part's look animation from where the
// velocity points in that bone's frame.
void cRider::updateAnimSpeeds()
{
    t4Vector velocity = Velocity - GroundVelocity;
    float speed = ~velocity;
    float sideLimit = kph2cps(15.0f);
    float upLimit = kph2cps(32.0f);
    float timeScale = bracket(0.5f, speed / kph2cps(60.0f), 2.0f);

    if (RiderAnim->getCurrentAnimSequence(kSEQR_HeadRel2nd)) {
        RiderAnim->getCurrentAnimSequence(kSEQR_HeadRel2nd)->TimeScale = timeScale;
    }
    if (RiderAnim->getCurrentAnimSequence(kSEQR_TorsoRel2nd)) {
        RiderAnim->getCurrentAnimSequence(kSEQR_TorsoRel2nd)->TimeScale = timeScale;
    }
    if (RiderAnim->getCurrentAnimSequence(kSEQR_LegsRel2nd)) {
        RiderAnim->getCurrentAnimSequence(kSEQR_LegsRel2nd)->TimeScale = timeScale;
    }

    if (AITick() % 6 != AIIndex % 6) { // PORT: the riders past the sixth too
        return;
    }

    bool stopped = speed <= kph2cps(5.0f);
    if (getControlState() == CS_Handplant) {
        stopped = false;
        velocity += t4Vector(0.0f, 0.0f, 1000.0f, 0.0f);
    }

    if (HeadRelAnim.IsActive) {
        tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_HeadRel2nd);
        tAIAnimID anim;
        if (stopped) {
            anim = static_cast<tAIAnimID>(0x19B);
        } else {
            tquat frame;
            if (IsRidingFakie) {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[HeadSkelIndex].Q) * HeadRelAnim.FakieRefQ;
            } else {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[HeadSkelIndex].Q) * HeadRelAnim.RefQ;
            }
            float side = velocity * frame.getXAxis();
            float up = velocity * frame.getZAxis();
            if (EA::Math::fAbs(up) > upLimit && EA::Math::fAbs(up) > EA::Math::fAbs(side)) {
                anim = static_cast<tAIAnimID>(up > 0.0f ? 0x19C : 0x19D);
            } else if (EA::Math::fAbs(side) > sideLimit) {
                anim = static_cast<tAIAnimID>(side < 0.0f ? 0x19F : 0x19E);
            } else {
                anim = static_cast<tAIAnimID>(0x1A0);
                if (velocity * frame.getYAxis() < 0.0f) {
                    anim = static_cast<tAIAnimID>(0x1A1);
                }
            }
        }
        if (anim != current) {
            RiderAnim->play(anim, false, -1.0f);
        }
    }

    if (TorsoRelAnim.IsActive) {
        tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_TorsoRel2nd);
        tAIAnimID anim;
        if (stopped) {
            anim = static_cast<tAIAnimID>(0x1A2);
        } else {
            tquat frame;
            if (IsRidingFakie) {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[MidSpineSkelIndex].Q) * TorsoRelAnim.FakieRefQ;
            } else {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[MidSpineSkelIndex].Q) * TorsoRelAnim.RefQ;
            }
            float side = velocity * frame.getXAxis();
            float up = velocity * frame.getZAxis();
            if (EA::Math::fAbs(up) > upLimit && EA::Math::fAbs(up) > EA::Math::fAbs(side)) {
                anim = static_cast<tAIAnimID>(up > 0.0f ? 0x1A3 : 0x1A4);
            } else if (EA::Math::fAbs(side) > sideLimit) {
                anim = static_cast<tAIAnimID>(side < 0.0f ? 0x1A6 : 0x1A5);
            } else {
                anim = static_cast<tAIAnimID>(0x1A7);
                if (velocity * frame.getYAxis() < 0.0f) {
                    anim = static_cast<tAIAnimID>(0x1A8);
                }
            }
        }
        if (anim != current) {
            RiderAnim->play(anim, false, -1.0f);
        }
    }

    if (LegsRelAnim.IsActive) {
        tAIAnimID current = RiderAnim->getCurrentAnimID(kSEQR_LegsRel2nd);
        tAIAnimID anim;
        if (stopped) {
            anim = static_cast<tAIAnimID>(0x1A9);
        } else {
            tquat frame;
            if (IsRidingFakie) {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[HipSkelIndex].Q) * LegsRelAnim.FakieRefQ;
            } else {
                frame = static_cast<const tquat&>(AnimModel->getSkelPose()[HipSkelIndex].Q) * LegsRelAnim.RefQ;
            }
            float side = velocity * frame.getXAxis();
            float up = velocity * frame.getZAxis();
            if (EA::Math::fAbs(up) > upLimit && EA::Math::fAbs(up) > EA::Math::fAbs(side)) {
                anim = static_cast<tAIAnimID>(up > 0.0f ? 0x1AA : 0x1AB);
            } else if (EA::Math::fAbs(side) > sideLimit) {
                anim = static_cast<tAIAnimID>(side < 0.0f ? 0x1AD : 0x1AC);
            } else {
                anim = static_cast<tAIAnimID>(0x1AE);
                if (velocity * frame.getYAxis() < 0.0f) {
                    anim = static_cast<tAIAnimID>(0x1AF);
                }
            }
        }
        if (anim != current) {
            RiderAnim->play(anim, false, -1.0f);
        }
    }
}

void cRider::initBoost()
{
    BoostPowerBar = mInitialBoostPower;
    if (mBoostMode == kBOOST_Off) { // kBOOST_Off
        BoostPowerBar = 0.0f;
    } else if (mBoostMode == kBOOST_Unlimited) { // kBOOST_Unlimited
        BoostPowerBar = 1.0f;
    }
}

// Fades the leg IK out during uber tricks and board-less wipeouts and back in otherwise (3 per second).
void cRider::updateLegIK()
{
    tAIAnimCategoryID category = RiderAnim->getCurrentAnimCategory(kSEQR_Body);
    if (category == kANCAT_Uber || category == kANCAT_UberGrind || category == kANCAT_WHitNoBoard ||
        category == kANCAT_WHitLoseBoard || category == kANCAT_WTumbleNoBoard || category == kANCAT_WSlideNoBoard ||
        category == kANCAT_WStuckNoBoard) {
        LegIK = rateslide(LegIK, 0.0f, 3.0f * TICK_DT);
    } else {
        LegIK = rateslide(LegIK, 1.0f, 3.0f * TICK_DT);
    }
}

void cRider::updateFocus()
{
    if (FocusBox != 0) {
        FocusBox->setPosition(Orientation.P);
    }
}

void cRider::updateOverlapList()
{
    OverlapList->geteverything(BoundBox);
}

// PS2 only: empty in the PSP build.
void cRider::updateSplitMiscFX()
{
    updateAttachedEmitters(Unknown88C);
    updateBoltOnFX(BoltOnFX);
}

// PS2 only: forwards to cRiderHandler::updateRiderFX (no PSP counterpart).
void cRider::updateRiderFX(bool unknown)
{
    RiderHandler->updateRiderFX(unknown);
}

void cRider::updateSplitPaused()
{
    updateOrientationImplicit();
    if (!mPlayingNIS) {
        updateAnimation(1.0f);
        updateSkeleton();
    }
}

// The first update step: refreshes the overlap list every third tick (or when the world's nodes changed, or
// while a playback runs), the NIS ground vectors, clears the collision state, then updates the terminal velocity
// and the time since finishing.
void cRider::updateSplit1()
{
    InTunnel = false;
    ShadowDrawn = 0;
    if (AITick() % 3 == AIIndex % 3 ||
        OverlapList->getdeletecount() != SSXApp->getGame()->getNash()->getdeletecount() ||
        SSXApp->getGame()->getPlaybackMan()->isActive()) {
        OverlapList->geteverything(BoundBox);
    }
    ResolveOffset = t4Vector::Zero;
    CollideIntersectInfo.Inst = 0;
    IntersectRIDList[0].m_ID = 0xFFFFFFFF;
    updateTerminalVelocity();
    if (PostFinishSec >= 0.0f) {
        PostFinishSec += TICK_DT;
    }
}

void cRider::updateSplit2()
{
    tControlCmd cmd;
    RiderHandler->getControlCmd(cmd);
    RiderHandler->updateControl(cmd);
}

// Decays the impact and bounce trackers, resets a rider who is stuck (diverging ground normals, a long airborne
// fall or too much bouncing), then updates the boost and the leg IK. The PSP build scales the decay rates by its
// tick time; the PS2 folds them with a 60 Hz tick.
void cRider::updateSplit3()
{
    SincePutBackSec += TICK_DT; // ONLINE
    const float kDivergenceDecay = 2.64f;
    const float kMaxDivergence = 4.5f;
    const float kMaxBouncey = 5.0f;
    const float kBounceyDecay = 1.3f;
    LastImpactNormal *= 1.0f - TICK_DT * 1.2f;
    NormalDivergence *= 1.0f - kDivergenceDecay * TICK_DT;
    AirBounceyFactor *= 1.0f - kBounceyDecay * TICK_DT;
    if (NormalDivergence > kMaxDivergence) {
        checkForReset(false, eAR_Stuck);
    } else if (getMotionState() == MS_Air ||
               (getMotionState() == MS_Wipeout && RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Air)) {
        if ((AirPredictor->isSimDone() && AirPredictor->getAirTimeLeft() > 45.0f) || AirBounceyFactor > kMaxBouncey) {
            checkForReset(false, eAR_Stuck);
        }
    }
    updateBoost();
    updateLegIK();
}

// Updates the animation speeds (updateAnimSpeeds), then steps every slider toward its terminus.
void cRider::updateSplit4()
{
    updateAnimSpeeds();
    Lean.Update();
    AnimLean.Update();
    TiltBwd.Update();
    Brake.Update();
    Crouch.Update();
    RailBalance.Update();
    AnimRailBalance.Update();
    HandplantBalance.Update();
    HandplantTilt.Update();
    RailBoardTolScale.Update();
    BoardPressInto.Update();
    BoardPressBal.Update();
    BoardPressPivot.Update();
    AirAdjRotFB.Update();
    AirAdjRotLR.Update();
    PrewindSpin.Update();
    PrewindFlip.Update();
    BoardAlign.Update();
    KneeOffset.Update();
}

void cRider::updateSplit5()
{
    RiderHandler->stepMotion();
}

void cRider::updateSplit6()
{
    if (!mPlayingNIS) {
        updateAnimation(TimeWarp);
    }
}

void cRider::updateSplit7()
{
    if (!mPlayingNIS) {
        updateSkeleton();
    }
}

// Resolves the motion, then moves the model by any offset the resolve left.
void cRider::updateSplit8()
{
    RiderHandler->resolveMotion();
    if (ResolveOffset != t4Vector::Zero) {
        AnimModel->applyOffset(ResolveOffset);
    }
}

void cRider::updateSplit9()
{
    AnimModel->buildSkelMatrices();
}

void cRider::updateSplit10()
{
    tInstanceRecord* instance = CollideIntersectInfo.Inst;
    if (instance) {
        if (instance->m_pActiveNode) {
            instance->m_pActiveNode->onCollide(&CollideInfo, &CollideIntersectInfo, this);
        } else {
            cWScriptMan::TheWScriptMan->doOnCollideScript(&CollideInfo, &CollideIntersectInfo, this);
        }
    }
    updateTestSurface();
    if (!mPlayingNIS) {
        updateTrackPath();
    }
    updateAIPath();
    updateFinishTest();
    if (!mPlayingNIS) {
        RiderMetrix->update();
    }
    updateFocus();
}

// Looks up the BE section of the ground patch, updates the rider's render state at its surface position and
// clears the handler's player lights.
void cRider::updateSplit11()
{
    if (PatchRID != tResourceID::Invalid()) {
        SectionID = SSXApp->getGame()->sectionOfWorld(PatchRID.m_Section); // ONLINE
    }
    cRenderStateMan::update(static_cast<eRenderStateQueryId>(getAIIndex()), SurfacePos.x, SurfacePos.y, -99999.0f);
    static_cast<cPlayerLights*>(RiderHandler)->Clear();
}

// Updates the world painter sounds, eases the vert angle toward the ground normal's angle from vertical (the
// short way round), then updates the danger level.
void cRider::updateSplit12()
{
    cAudioInterface::bxAudio()->UpdateAudioWorldPainter(this);
    if (isGroundNormalValid()) {
        t2Vector horizontal(GroundNormal);
        float angle = EA::Math::fATan2(~horizontal, GroundNormal.z);
        float delta = angle - VertAngle;
        if (delta > EA::Math::kPi) {
            delta -= EA::Math::kPi * 2.0f;
        } else if (delta < -EA::Math::kPi) {
            delta += EA::Math::kPi * 2.0f;
        }
        VertAngle += delta * tickPart(0.15f);
    }
    updateDangerLevel();
}

// Turns the rider towards the orientation whose up axis is axis (and, given a velocity, whose front follows it),
// by at most maxAngle per second, blend times the remaining angle.
void cRider::alignRiderAxis(const t4Vector& axis, const t4Vector& velocity, float blend, float maxAngle)
{
    tquat target = static_cast<const tquat&>(Orientation.Q);
    target.prerotateto(static_cast<const tquat&>(Orientation.Q).getZAxis(), axis);
    if (velocity != t4Vector::Zero) {
        t4Vector local = target.invxform(velocity);
        target.prerotate(axis, -EA::Math::fATan2(local.x, local.y));
    }

    tquat delta = target * static_cast<const tquat&>(Orientation.Q).invert();
    float angle;
    t4Vector turnAxis;
    delta.getAngleAxis(angle, turnAxis);
    angle = (ps2_min(maxAngle, angle * blend)) * TICK_DT; // g++ min: fMin keeps the operands swapped
    // The turn reuses delta (retail keeps both in one stack slot), built w first as tquat::setrotation does.
    {
        float s, c;
        EA::Math::fSinCos(angle * 0.5f, s, c);
        delta = tQuaternion(c, s * turnAxis.x, s * turnAxis.y, s * turnAxis.z);
    }
    static_cast<tquat&>(Orientation.Q) = delta * Orientation.Q;
    updateOrientationImplicit();
}

// PS2 only: the render step of the effect updateSplitMiscFX updates (called from cAI::render).
void cRider::renderMiscFX()
{
    Unknown88C->render();
}

// GCC 2.x named return value ("return pos"): retail builds the vector straight into the caller's result, which
// a local plus "return" doesn't reproduce (it builds on the stack and copies with lq/sq).
t4Vector cRider::getEventStartPos()
{
    t4Vector pos;
    tPathStartpoint* start = SSXApp->Paths->getStartpoint(kPATH_START_Default, AIIndex);
    pos.x = start->Pos.x;
    pos.y = start->Pos.y;
    pos.z = start->Pos.z;
    pos.w = 1.0f;
    return pos;
}

// The same limit isInVertZone tests (about 53 degrees in radians; no natural expression gives its bits).
float cRider::getVertDangerAngleMin()
{
    return 0.925081968f;
}

// Whether the vert angle is past the vert zone limit on either side.
bool cRider::isInVertZone()
{
    // No natural expression gives retail's bits (about 53 degrees in radians).
    float limit = 0.925081968f;
    return VertAngle >= limit || VertAngle < -limit;
}

bool cRider::isVertZoneApplicable()
{
    return isGroundNormalValid();
}

void cRider::updateDangerLevel()
{
    int oldLevel = DangerLevel;
    DangerLevel = SSXApp->getGame()->getAI()->getDangerMan()->GetRiderDangerLevel(AIIndex);
    if (DangerLevel == 0 && isVertZoneApplicable() && isInVertZone()) {
        DangerLevel = 1;
    }
    if (oldLevel != DangerLevel) {
        RiderMetrix->evDangerLevelChange(DangerLevel);
    }
}

// The tick the rider should finish on at its average speed so far (at least 30 less its AI index per tick).
int cRider::estimateFinishTick()
{
    int tick = SSXApp->getGame()->getAI()->getEventTimerTick();
    float rate = (getTotalPathDistance() - DistanceLeft) / tick;
    if (rate < 30.0f - getAIIndex()) {
        rate = 30.0f - getAIIndex();
    }
    return tick + static_cast<int>(DistanceLeft / rate);
}

// The points so far plus the same rate over the rest of the path (less its last 1000 units).
int cRider::estimateFinishScore()
{
    int points = getMetrix()->getTotals().TotalPoints + 1;
    float travelled = getTotalPathDistance() - DistanceLeft;
    if (travelled < 1.0f) {
        travelled = 1.0f;
    }
    float rate = points / travelled;
    float remaining = DistanceLeft - 1000.0f;
    if (remaining < 0.0f) {
        remaining = 0.0f;
    }
    return points + static_cast<int>(remaining * rate);
}

// Answers a mission script's question about the rider: a state test (0 or 1) or a points total. Stall, off-axis and
// inverted are not answered on the PS2 (0).
int cRider::getMissionInt(eMissionQuery query) const
{
    int result;
    switch (query) {
    case kMQ_Wipeout:
        return getMotionState() == MS_Wipeout;
    case kMQ_Reset:
        return getControlState() == CS_Reset;
    case kMQ_Air: {
        bool air = false;
        if (getMotionState() == MS_Air ||
            (getMotionState() == MS_Wipeout && RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Air)) {
            air = true;
        }
        return air;
    }
    case kMQ_Ground:
        return getMotionState() == MS_Ground;
    case kMQ_Railslide:
        return getMotionState() == MS_Railslide;
    case kMQ_GrabHeld:
        result = 0;
        if (getControlState() == CS_Spin) {
            result = RiderHandler->isGrabHeld() != 0;
        }
        return result;
    case kMQ_TweakHeld:
        result = 0;
        if (getControlState() == CS_Spin) {
            result = RiderHandler->isTweakHeld() != 0;
        }
        return result;
    case kMQ_UberHeld:
        result = 0;
        if (getControlState() == CS_Spin) {
            result = RiderHandler->isUberHeld() != 0;
        }
        return result;
    case kMQ_NosePress:
        return PressMode == kPM_Nose;
    case kMQ_TailPress:
        return PressMode == kPM_Tail;
    case kMQ_Boosting:
        return BoostWarp != 0.0f;
    case kMQ_TotalPoints:
        return RiderMetrix->getTotals().TotalPoints;
    case kMQ_NumPerfectLanding:
        return RiderMetrix->getTotals().NumPerfectLandingBonus;
    case kMQ_NumLastSecondLanding:
        return RiderMetrix->getTotals().NumLastSecondLandingBonus;
    case kMQ_TotalStylePoints:
        return RiderMetrix->getTotals().TotalStylePoints;
    case kMQ_Punching:
        result = 0;
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
            if (RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(0)) {
                result = RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1) == 0;
            }
        }
        return result;
    }
    return 0;
}

int cRider::getIdentity() const
{
    cBENewPlayerInterface* player = static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer));
    return player->getRiderCharID(AIIndex);
}

int cRider::getCheatIdentity()
{
    cBENewPlayerInterface* player = static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer));
    return player->getRiderCheatCharID(AIIndex);
}

// True on the ground (motion state 0), or in motion state 2 (wipeout) while the wipeout motion's state is 0.
bool cRider::isGroundNormalValid() const
{
    bool valid = false;
    if (getMotionState() == MS_Ground ||
        (getMotionState() == MS_Wipeout && RiderHandler->getWipeoutMotionState() == cWipeoutMotionState::kWMS_Ground)) {
        valid = true;
    }
    return valid;
}

// Ends a screen transition that a rider started on this rider's view.
void cRider::cancelRiderTransitions()
{
    if (SSXApp->getGame()->getViewMan() != 0 && getViewIndex() >= 0 &&
        SSXApp->getGame()->getTransitionMan(getViewIndex())->GetTransitionInitiator() == eTransitionInitiator_Rider) {
        SSXApp->getGame()->getTransitionMan(getViewIndex())->EndTransition();
    }
}

// Adds a boost to the velocity. A rider launching into the air has the flight predicted again, with a
// terminal velocity of 120 km/h (kph2cps in the PSP build).
void cRider::applyBoost(const t4Vector& boost)
{
    Velocity += boost;
    if (Given) { // ONLINE
        Given->push_back({ tGiven::kGiven_Boost, AIIndex, 0, 0.0f, boost, t4Vector::Zero });
        return;
    }
    if (getMotionState() == MS_Air) {
        AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 120.0f * (100000.0f / 3600.0f));
    }
}

// Records the finish: the online finished flags, the metrix, the finish tick, the game mode, the end-race camera
// and the finish sound.
void cRider::doFinishEvent()
{
    cGameComm* gameComm = cGameComm::mGameComm;
    if (gameComm != 0 && !DidNotFinish && Human) {
        if (Local) {
            gameComm->mLocalFinishedRace = true;
        } else {
            gameComm->mRemoteFinishedRace = true;
        }
    }
    RiderMetrix->evFinishRace();
    FinishTick = SSXApp->Game->AI->EventTimerTick + PenaltyTick;
    if (PostFinishSec < 0.0f) {
        PostFinishSec = 0.0f;
    }
    cGameModeMan* gameModeMan = SSXApp->GameModeMan;
    gameModeMan->raceFinish(getAIIndex(), &RiderMetrix->Totals);
    if (ViewIndex >= 0 && SSXApp->Game->ViewMan) { // ONLINE: there may be no camera
        SSXApp->Game->ViewMan->getView(ViewIndex)->getChaseController()->switchCamera_EndRace();
    }
    cAudioInterface::bxAudio()->OnFinishEvent(this);
    if (DidNotFinish == true) {
        ShouldCelebrateAtFinish = 0;
    }
}

// For a human rider still racing (not in half pipe): in a timed event with checkpoints, running out of time means
// did not finish. A rider marked as not finished gets the finish event in game state 4. Returns whether the rider
// is past the finish line.
bool cRider::updateFinishTest()
{
    if (isHuman() && !isPastFinishLine()) {
        cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
        if (race->getGameMode() == kGAMEMODE_FREERIDE) {
            return isPastFinishLine();
        }
        if (SSXApp->getGameManager()->isTimed() && !cBERules::getNoCheckPoints()) {
            int tick = SSXApp->getGame()->getAI()->getEventTimerTick();
            if (SSXApp->getGameManager()->getTimeLimitSec() * 60 < tick) {
                setDidNotFinish(true);
                doFinishEvent();
                cAudioInterface::bxAudio()->PlayFinishSpeech(this, 2);
                return isPastFinishLine();
            }
        }
        if (getDidNotFinish() == true && SSXApp->getGame()->getCurrentState() == 4) {
            doFinishEvent();
        }
    }
    return isPastFinishLine();
}

void cRider::setUbersAllowed(int allowed)
{
    UbersAllowed = allowed;
    if (!allowed) {
        UberState = eUS_None;
        UberStateSec = 0.0f;
    }
}

// Pushes a human rider along the environment's wind (10 to 50 km/h) while it moves slower than the wind along
// the wind's direction.
void cRider::updateWind()
{
    if (Human) {
        float maxSpeed = 50.0f * (100.0f / 3.6f);
        float speed = cRenderStateMan::PlayerWindIntensity(static_cast<eRenderStateQueryId>(AIIndex)) * (100.0f / 3.6f);
        if (speed > maxSpeed) {
            speed = maxSpeed;
        }
        if (speed >= 10.0f * (100.0f / 3.6f)) {
            float angle = deg2rad(cRenderStateMan::WindRotation(static_cast<eRenderStateQueryId>(AIIndex)));
            t4Vector direction;
            direction.z = 0.0f;
            direction.w = 0.0f;
            cSinCosTable::sincos(angle, direction.y, direction.x);
            float deficit = speed - Velocity * direction;
            if (deficit > direction.z) { // retail compares with the stored zero z, not a constant
                t4Vector boost = direction * deficit * (0.9f * TICK_DT);
                applyBoost(boost);
            }
        }
    }
}

void cRider::updateTestSurface()
{
}

} // namespace ssx::online::ssx3::game
