// Copied from SSX Tricky's decomp (ai/motion/airmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "input/input.h"
#include "intersect/worldboarder.h"
#include "intersect/worldline.h"
#include "math/eamath.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cAirMotion::gainFocus(int previous)
{
    AirPredictor.startLaunchIntoAir();
    cBoarder* rider = this;
    rider->CurGrab = kIS_NoGrab;
    rider->TweakState = 0;
    rider->GrabHoldTicks = 0;
    gpBXAudio->Lift(rider, rider->ControlState == CS_NaturalAir);
}

void cAirMotion::loseFocus(int next)
{
    cBoarder* rider = this;
    rider->HasTrickBoost = 0;
    rider->TrickBoostSec = 0.0f;
}

// Moves the rider one frame through the air, and lets them land, knock against something or fall.
void cAirMotion::resolve()
{
    predictFlight(TimeWarp * TICK_DT, Position, Velocity, 0);
    AirPredictor.updateTimes();
    if (AirPredictor.GuessLandSurface != eST_Undefined) {
        if (SurfaceType != AirPredictor.GuessLandSurface) {
            SurfaceType = AirPredictor.GuessLandSurface;
            SurfaceChanged = 0x80000001;
        } else if (SurfaceChanged >= 0) {
            SurfaceChanged = 0;
        }
    }
    tIntersectInfo info;
    int inAir = 1;
    float closing = 0.0f;
    const t4Vector& up = RiderMatrix.getZAxis();
    t4Vector offset(-Model.Skeletons[Model.PartSkeletons[0]].getMiddle(), 1.0f);
    t4Vector base = RiderMatrix * offset;
    t4Vector start = base + -100.0f * up;
    t4Vector end = base + 200.0f * up;
    cWorldLine line(start, end, 0.5f, kIntPrecision_Med);
    float depth = terrainIntersect(&gCourseData, &line, &info, &GroundHint);
    if (depth >= 0.0f) {
        GroundNormal = info.Inorm;
        closing = GroundNormal * Velocity;
        if (closing < 0.0f) {
            // Near the ground: how high above it would the board be without the spin and the flip, which turn the rider about
            // the middle of the body? Close enough, they land.
            tquat turned = Rotation;
            t4Vector position = Position;
            float sine;
            float cosine;
            fSinCos(SpinAngle * -0.5f, &sine, &cosine);
            tquat untwist(cosine, 0.0f, 0.0f, sine);
            fSinCos(FlipAngle * -0.5f, &sine, &cosine);
            untwist *= tquat(cosine, sine, 0.0f, 0.0f);
            turned *= untwist;
            t4Vector foot(0.0f, 0.0f, Model.Skeletons[Model.PartSkeletons[0]].getMiddle().Vector.Z, 0.0f);
            t4Vector offset = turned.xform(untwist.invxform(foot) - foot);
            Position += offset;
            bool found = updateGround();
            Position = position;
            if (found) {
                closing = GroundNormal * Velocity;
                if (SnowOffset < cAppMan::TheAppMan->Game->SnowCache->SurfData[SurfaceType].AirHeight * 0.5f) {
                    inAir = 0;
                    if (SnowOffset < 0.0f) {
                        Position = SurfacePos - offset;
                        SnowOffset = 0.0f;
                    }
                }
            }
        }
    }
    // Still in the air: what do they hit?
    if (inAir) {
        checkRailBoardCollisions();
        checkObjectCollisions();
        SphereTree.setSphMask(0xCF); // the body, the head, the elbows and the hands
        cWorldBoarder test(&SphereTree, false);
        float hit = terrainIntersect(&gCourseData, &test, &info, 0);
        if (hit > 0.0f) {
            t4Vector push = 1.1f * info.Inorm * hit;
            moveFromCollision(push);
            Position += push;
            closing = info.Inorm * Velocity;
            if (closing < 0.0f) {
                // They only knock against it when they are upright enough, and the faster, the more so. Otherwise they fall.
                float limit = closing * (-1.0f / kph2cps(80.0f));
                limit = (limit > 1.0f ? 1.0f : limit) * 0.3f + 0.6f;
                if (info.Inorm * up > limit) {
                    t4Vector cross = up % info.Inorm;
                    float length = ~cross;
                    if (EA::Math::fAbs(length) > 0.00001f) {
                        cross /= length;
                        float angle = EA::Math::fASin(length);
                        if (angle > deg2rad(6.0f)) {
                            angle = deg2rad(6.0f);
                        }
                        float sine;
                        float cosine;
                        fSinCos(angle * 0.5f, &sine, &cosine);
                        tquat turn(cosine, sine * cross.Vector.X, sine * cross.Vector.Y, sine * cross.Vector.Z);
                        Rotation = multiply(turn, Rotation);
                        updateOrientationImplicit();
                    }
                    Velocity -= closing * info.Inorm;
                } else {
                    tCollideInfo wipeOut;
                    wipeOut.Pos = info.Ipos;
                    wipeOut.Direct = !Velocity;
                    wipeOut.Reflect = info.Inorm;
                    wipeOut.Vel = closing;
                    rumbleOnHit(info.Ipos, Velocity, info.Inorm);
                    flagEventWipeout(wipeOut);
                    flagEventBoostPowerUp(RiderMetrix.evWipeout(0));
                }
            }
        }
        SphereTree.sphMask = 0xFFFFFFFF;
    } else {
        // On the ground: they land, or fall.
        AirPredictor.land();
        Handler->setLandCrouch(closing);
        rumble(closing * -0.00072000007f); // 1 at 50 km/h
        if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_LandBobble) {
            RiderAnim.blendOutAll();
        }
        float turn;
        float lean;
        if (checkLanding(GroundNormal, turn, lean)) {
            LastLandSpeed = -closing;
            bool fakie = IsRidingFakie != Entry->IsGoofy;
            if (EA::Math::fAbs(turn) > EA::Math::kPi / 2.0f) {
                fakie = !fakie;
            }
            playLandAnim(turn, lean, closing);
            lean = bracket(deg2rad(15.0f), EA::Math::fAbs(lean), deg2rad(50.0f));
            if (lean > deg2rad(15.0f)) {
                Velocity *= lean * -0.245418459f + 1.06425035f;
            }
            turn = bracket(25.0f * (EA::Math::kPi / 180.0f), EA::Math::fAbs(turn), deg2rad(80.0f));
            if (turn > deg2rad(25.0f)) {
                Velocity *= turn * -0.260324538f + 1.11358798f;
            }
            int uberTricks = RiderMetrix.Totals.NumUberTricks;
            float trickPower = RiderMetrix.evLand(0, fakie, GroundNormal.Vector.Z < 0.7f);
            flagEventBoostPowerUp(trickPower);
            // The power of a trick that makes the rider glad, by the player's rank.
            float levels[10] = { 0.75f, 0.68f, 0.6f, 0.55f, 0.5f, 0.45f, 0.4f, 0.35f, 0.3f, 0.25f };
            if (RiderMetrix.Totals.NumUberTricks > uberTricks) {
                setTrickScore(2.0f);
                scheduleGoodReaction(1, 100.0f);
                if (hasAllUberTricks() && uberTricks < 6) {
                    SayUberTrick(gpBXAudio, this);
                }
                NextUberTrick = (NextUberTrick + 1) % 4;
            } else if (trickPower > levels[Entry->Rank]) {
                scheduleGoodReaction(1, trickPower);
            }
            Handler->addLanding(closing);
            gpBXAudio->Land(this, trickPower);
        } else {
            LastLandSpeed = -closing;
            tCollideInfo wipeOut;
            wipeOut.Pos = info.Ipos;
            wipeOut.Direct = !Velocity;
            wipeOut.Reflect = info.Inorm;
            wipeOut.Vel = closing;
            rumbleOnHit(info.Ipos, Velocity, info.Inorm);
            flagEventWipeout(wipeOut);
            flagEventBoostPowerUp(RiderMetrix.evWipeout(0));
        }
        endHighlight();
    }
}

// t4vect::operator-() const in the PSP build.
static inline t4Vector operator-(const t4Vector& a) { return -1.0f * a; }

// Starts the landing: picks the animation by how far the rider is turned and leans, and how fast they fall.
void cAirMotion::playLandAnim(float turn, float lean, float fall)
{
    bool backwards = EA::Math::kPi / 2.0f < EA::Math::fAbs(turn);
    bool leaning = lean < deg2rad(-45.0f);
    bool hard = fall < -2777.1052f; // 100 km/h
    setMotionState(MS_Ground);
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab) {
        cBoarder* rider = this;
        rider->Crouch.set(1.0f);
        rider->Brake.clear();
        rider->Lean.clear();
        rider->AnimLean.clear();
        rider->RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
        setControlState(CS_LandNormal);
    } else if (BoardKind == kBoard_Alpine) {
        if (backwards) {
            IsRidingFakie = !IsRidingFakie;
            float direction = IsRidingFakie ? EA::Math::kPi : 0.0f;
            cBoarderAnim* animation = &RiderAnim;
            animation->HeadingOffset = minradian(direction);
            rotateOrientation(Up, EA::Math::kPi);
            RiderAnim.changeHeadingOffset(-EA::Math::kPi);
            SlipDir = -SlipDir;
            DigDir = -DigDir;
            if (IsRidingFakie != Entry->IsGoofy) {
                RiderAnim.play(kAID_L_FAKIE, 0, PLAY_FROM_START);
            } else {
                RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
            }
            setControlState(CS_LandHard);
        } else if (IsRidingFakie != Entry->IsGoofy) {
            RiderAnim.play(kAID_L_FAKIE, 0, PLAY_FROM_START);
            setControlState(CS_LandHard);
        } else if (hard) {
            RiderAnim.play(kAID_L_ATOMIC, 0, PLAY_FROM_START);
            setControlState(CS_LandHard);
        } else if (leaning) {
            RiderAnim.play(kAID_L_TAIL, 0, PLAY_FROM_START);
            setControlState(CS_LandHard);
        } else {
            RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
            setControlState(CS_LandNormal);
        }
    } else if (leaning || hard) {
        if (backwards) {
            if (leaning) {
                RiderAnim.play(kAID_L_TAILBWD, 0, PLAY_FROM_START);
            } else {
                RiderAnim.play(kAID_L_ATOMICBWD, 0, PLAY_FROM_START);
            }
        } else if (leaning) {
            RiderAnim.play(kAID_L_TAIL, 0, PLAY_FROM_START);
        } else {
            RiderAnim.play(kAID_L_ATOMIC, 0, PLAY_FROM_START);
        }
        setControlState(CS_LandHard);
    } else {
        RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
        setControlState(CS_LandNormal);
    }
}

} // namespace ssx::online::tricky::ride
