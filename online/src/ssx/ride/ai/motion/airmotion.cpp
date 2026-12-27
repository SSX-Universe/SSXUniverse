// Copied from SSX (2000)'s decomp (ai/motion/airmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "input/input.h"
#include "ai/boarderhandler.h"
#include "intersect/worldboarder.h"
#include "intersect/worldline.h"
#include "math/eamath.h"
#include "ai/riderplayer.h"
#include "ai/riderscore.h"
#include "math/quat.h"
#include "ai/ridermetrix.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// The surface's record (descriptive name); the assert leaves a lone sltiu.
static inline const tSurfData* getSurface(const cSurfPropCache* table, int surface)
{
    ASSERT(static_cast<unsigned int>(surface) < eST_Num);
    return &table->SurfData[surface];
}

// Starts to predict the jump; no grab yet.
void cAirMotion::gainFocus(int previous)
{
    AirPredictor.startLaunchIntoAir();
    CurGrab = kIS_NoGrab;
    TweakState = kTweak_None;
    GrabHoldTicks = 0;
}

void cAirMotion::loseFocus(int next)
{
    HasTrickBoost = 0;
}

// Moves the rider one frame through the air, and lets him land, knock against something or fall.
void cAirMotion::resolve()
{
    predictFlight(TimeWarp * TICK_DT, Position, Velocity);
    Speed = ~Velocity;
    AirPredictor.updateTimes();
    int surface = AirPredictor.getGuessLandSurface();
    if (surface != eST_Undefined) {
        ASSERT(static_cast<unsigned int>(surface) < eST_Num);
        if (SurfaceType != surface) {
            SurfaceType = surface;
            SurfaceChanged = 0x80000001;
        } else if (SurfaceChanged >= 0) {
            SurfaceChanged = 0;
        }
    }
    tIntersectInfo info;
    bool inAir = true;
    float closing = 0.0f;
    t4Vector start = Position + -100.0f * Up;
    t4Vector end = Position + 200.0f * Up;
    cWorldLine line(start, end, 0.5f, kIntPrecision_Med);
    float depth = terrainIntersect(&gCourseData, &line, &info, &GroundHint);
    if (depth >= 0.0f) {
        GroundNormal = info.Inorm;
        closing = GroundNormal * Velocity;
        if (closing < 0.0f && updateGround()) {
            closing = GroundNormal * Velocity;
            if (SnowOffset < getSurface(gApplication.getGame()->SnowCache, SurfaceType)->AirHeight * 0.5f) {
                inAir = false;
                if (SnowOffset < 0.0f) {
                    Position = SurfacePos;
                    SnowOffset = 0.0f;
                }
            }
        }
    }
    if (inAir) {
        catchRail();
        checkObjectCollisions();
        SphereTree.setSphMask(0xCF);
        cWorldBoarder test(&SphereTree, false);
        float hit = terrainIntersect(&gCourseData, &test, &info, 0);
        if (hit > 0.0f) {
            t4Vector push = info.Inorm * 1.1f * hit;
            moveFromCollision(push);
            Position += push;
            closing = info.Inorm * Velocity;
            if (closing < 0.0f) {
                float limit = closing * (-1.0f / (80.0f * (100000.0f / 3600.0f)));
                limit = (limit > 1.0f ? 1.0f : limit) * 0.3f + 0.6f;
                if (info.Inorm * Up > limit) {
                    t4Vector cross = Up % info.Inorm;
                    float length = ~cross;
                    cross /= length;
                    float angle = EA::Math::fASin(length);
                    if (angle > 0.104719758f) {
                        angle = 0.104719758f;
                    }
                    float sine;
                    float cosine;
                    fSinCos(angle * 0.5f, &sine, &cosine);
                    tquat turn(cosine, sine * cross.Vector.X, sine * cross.Vector.Y, sine * cross.Vector.Z);
                    Rotation = multiply(turn, Rotation);
                    updateOrientationImplicit();
                    Velocity -= info.Inorm * closing;
                    Speed = ~Velocity;
                } else {
                    tCollideInfo wipeOut;
                    wipeOut.Pos = info.Ipos;
                    wipeOut.Direct = !Velocity;
                    wipeOut.Reflect = info.Inorm;
                    wipeOut.Vel = closing;
                    rumbleOnHit(info.Ipos, Velocity, info.Inorm);
                    startWipeout(&wipeOut);
                    flagEventBoostPowerUp(getScoring()->evWipeout(false));
                }
            }
        }
        SphereTree.setSphMask(0xFFFFFFFF);
    } else {
        AirPredictor.land();
        Handler->setLandCrouch(closing);
        // The factor is 0xBA3CBE63, one step from -0.00072 (-1 over 50 km/h in cm/s), which gives 0xBA3CBE62.
        rumble(closing * -0.00072000007f);
        float headingOff;
        float lean;
        if (checkLanding(GroundNormal, headingOff, lean)) {
            LastLandSpeed = -closing;
            bool fakie = IsRidingFakie != Entry->Goofy;
            if (EA::Math::fAbs(headingOff) > 1.57079637f) {
                fakie = !fakie;
            }
            playLandAnim(headingOff, lean, closing);
            lean = bracket(0.261799395f, EA::Math::fAbs(lean), 0.87266463f);
            if (lean > 0.261799395f) {
                Velocity *= lean * -0.245418459f + 1.06425035f;
            }
            headingOff = bracket(0.436332315f, EA::Math::fAbs(headingOff), 1.39626336f);
            if (headingOff > 0.436332315f) {
                Velocity *= headingOff * -0.260324538f + 1.11358798f;
            }
            Speed = ~Velocity;
            bool steep = GroundNormal.Vector.Z < 0.7f;
            flagEventBoostPowerUp(evLand(getScoring(), 0, fakie, steep));
            Handler->addLanding(closing);
        } else {
            tCollideInfo wipeOut;
            wipeOut.Pos = info.Ipos;
            wipeOut.Direct = !Velocity;
            wipeOut.Reflect = info.Inorm;
            wipeOut.Vel = closing;
            rumbleOnHit(info.Ipos, Velocity, info.Inorm);
            startWipeout(&wipeOut);
            flagEventBoostPowerUp(getScoring()->evWipeout(false));
        }
    }
}

// Descriptive names.
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }

// Starts the landing: picks the animation by how far the rider is turned and leans, and how fast he falls.
void cAirMotion::playLandAnim(float turn, float lean, float fall)
{
    bool backwards = 1.5707964f < EA::Math::fAbs(turn);
    bool leaning = lean < -0.7853982f;
    bool hard = fall < -2777.1052f;
    setMotionState(MS_Ground);
    cRiderAnim* player = RiderAnim;
    if (isClipType(player->CurrentAnimID, kAnimCategory_Grab)) {
        Crouch.set(1.0f);
        Brake.clear();
        Lean.clear();
        RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
        setControlState(CS_LandNormal);
    } else if (BoardKind == kBoard_Alpine) {
        if (backwards) {
            IsRidingFakie ^= 1;
            player->setHeadingOffset(IsRidingFakie ? 3.1415927f : 0.0f);
            rotateOrientation(Up, 3.1415927f);
            RiderAnim->changeHeadingOffset(-3.1415927f);
            SlipDir = -SlipDir;
            DigDir = -DigDir;
            if (IsRidingFakie != Entry->Goofy) {
                RiderAnim->play(kAID_L_FAKIE, 0, kClipPoint_Start);
            } else {
                RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
            }
            setControlState(CS_LandHard);
        } else if (IsRidingFakie != Entry->Goofy) {
            RiderAnim->play(kAID_L_FAKIE, 0, kClipPoint_Start);
            setControlState(CS_LandHard);
        } else if (hard) {
            RiderAnim->play(kAID_L_ATOMIC, 0, kClipPoint_Start);
            setControlState(CS_LandHard);
        } else if (leaning) {
            RiderAnim->play(kAID_L_TAIL, 0, kClipPoint_Start);
            setControlState(CS_LandHard);
        } else {
            RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
            setControlState(CS_LandNormal);
        }
    } else if (leaning || hard) {
        if (backwards) {
            if (leaning) {
                RiderAnim->play(kAID_L_TAILBWD, 0, kClipPoint_Start);
            } else {
                RiderAnim->play(kAID_L_ATOMICBWD, 0, kClipPoint_Start);
            }
        } else if (leaning) {
            RiderAnim->play(kAID_L_TAIL, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_L_ATOMIC, 0, kClipPoint_Start);
        }
        setControlState(CS_LandHard);
    } else {
        RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
        setControlState(CS_LandNormal);
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

void changeMixerHeadingOffset(cAnimPlayer* player, float value)
{
    player->List.changeHeadingOffset(value);
}

// A header inline's copy, out of line.
t4Vector airMotionScaleVector(const t4Vector& a, float scale)
{
    return a * scale;
}

// No rail, and no chatter of the board yet.
void cGroundMotion::gainFocus(int previous)
{
    KneeOffset = 0.0f;
    RailslideMode = kRSM_None;
    cGroundMotionState::ChatterTime = 0.0f;
}
} // namespace ssx::online::ssx1::ride
