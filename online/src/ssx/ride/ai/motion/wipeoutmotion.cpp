// Copied from SSX (2000)'s decomp (ai/motion/wipeoutmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "math/quat.h"
#include "intersect/worldboarder.h"
#include "intersect/worldline.h"
#include "math/eamath.h"
#include "ai/riderplayer.h"
#include "intersect/intersect.h"
#include "math/matrix3.h"
#include "animation/animbank.h"
#include "ai/boarderground.h"
#include "intersect/riderspheretree.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
static const int gGetUpSphereMask = 0xFC3; // the spheres to test while he gets up
// What a hit is made of here (tCollideInfo's four vectors, position, direction, reflection and speed).
// Descriptive name: the dot product in line.
static inline float dot3(const t3Vector& a, const t3Vector& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z;
}

static inline const tSurfData* getSurface(const cSurfPropCache* table, int surface)
{
    ASSERT(static_cast<unsigned int>(surface) < eST_Num);
    return &table->SurfData[surface];
}

// The inverse rotation in line, the form this game's tquat::xform has (math/quat.h's invxform calls out of line).
static inline t4Vector unrotate(const tquat& q, const t4Vector& v)
{
    ASSERT(v.Vector.W == 0.0f);
    const t3Vector& axis = q.imaginary();
    const t3Vector& p = reinterpret_cast<const t3Vector&>(v);
    t3Vector cross = axis % p;
    t3Vector cross2 = axis % cross;
    return t4Vector(p - (q.W + q.W) * cross + 2.0f * cross2, 0.0f);
}

extern int kLyingSphereMask; // the spheres to test while he lies
typedef tIntersectInfo tWipeOutContact; // ONLINE: the same here

// Descriptive name: surfaces 6, 9 and 10 can't be got up on.
static inline bool isSafeSurface(int type)
{
    return type != 6 && type != 9 && type != 0xA;
}

// Descriptive name.
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }

typedef tCollideInfo tWipeOutHit;

// Takes the body over from the animation and starts to fall.
void cWipeOutMotion::gainFocus(int previous)
{
    setupBody();
    RiderAnim->reset();
    if (Entry->Goofy && BoardKind == kBoard_Alpine) {
        RiderAnim->IsFlipped = kTrue;
        RiderAnim->setHeadingOffset(3.1415927f);
        IsRidingFakie = 1;
    } else {
        RiderAnim->IsFlipped = kFalse;
        RiderAnim->setHeadingOffset(0.0f);
        IsRidingFakie = 0;
    }
    cWipeoutMotionState::InAirSec = 0.0f;
    cWipeoutMotionState::WipeoutSec = 0.0f;
    cWipeoutMotionState::OnGroundSec = 0.0f;
    SurfaceType = eST_Rock_WipeOut;
    RailslideMode = kRSM_None;
    playFallAnim();
}

// Lets the rider fall, or slide on his back or belly, until he can get up.
void cWipeOutMotion::resolve()
{
    float time = TimeWarp * TICK_DT;
    int animation = RiderAnim->CurrentAnimID;
    cWipeoutMotionState::WipeoutSec += time;
    if (animation == kAID_CC_BUTTSLIDE || animation == kAID_CC_FACESLIDE) {
        cWipeoutMotionState::OnGroundSec += time;
        const tSurfData* surface = getSurface(gApplication.getGame()->SnowCache, SurfaceType);
        float along = GroundNormal.Vector.Z * surface->Gravity;
        t4Vector accel(GroundNormal.Vector.X * along, GroundNormal.Vector.Y * along, along - surface->Gravity, 0.0f);
        Position += Velocity * TICK_DT;
        Velocity += accel * TICK_DT;
        Velocity *= tickKeep(0.98333335f);
        float offset = bracket(tickStep(-8.333333f), SnowOffset + PowderDepth1G, tickStep(8.333333f));
        Position -= GroundNormal * offset;
        SnowOffset -= offset;
        Velocity -= GroundNormal * (Velocity * GroundNormal);
        Speed = ~Velocity;
        if (!findGround() || GroundNormal.Vector.Z < 0.3f || !isSafeSurface(SurfaceType)) {
            RiderAnim->play(kAID_F_FALLINGCYCLE, 0, kClipPoint_Start);
            WipeOut.Pos = Position;
            WipeOut.Direct = GroundNormal;
            WipeOut.Reflect = GroundNormal;
            WipeOut.Vel = Speed;
            setupBody();
        }
        t4Vector side = GroundNormal % Forward;
        if (animation == kAID_CC_FACESLIDE) {
            side = -side;
        }
        float sine = ~side;
        if (sine > 0.00001f) {
            side /= sine;
            if (sine > 0.99999f) {
                sine = 0.99999f;
            }
            float turn = -EA::Math::fASin(sine) * tickPart(1.0f / 12.0f);
            rotateOrientation(side, turn);
        }
        float slow = cWipeoutMotionState::OnGroundSec * 694.4444f + 833.3333f;
        slow = 2222.2222f < slow ? 2222.2222f : slow;
        if (sine < 0.1f && Speed < slow && EA::Math::fAbs(Forward * GroundNormal) > 0.9f && updateGround()) {
            playGetUpAnim();
            return;
        }
        SphereTree.setSphMask(gGetUpSphereMask);
        checkObjectCollisions();
        checkTerrainCollision();
        SphereTree.setSphMask(0xFFFFFFFF);
    } else {
        bool damped = true;
        t4Vector push;
        float height = (PowderDepth1G + 10.0f) * 0.5f * (GroundNormal.Vector.Z < 0.0f ? 0.0f : GroundNormal.Vector.Z);
        if (height <= 0.0f) {
            height = 0.0f;
        } else {
            push = GroundNormal * height;
            moveFromCollision(push);
        }
        tIntersectInfo info;
        stepBody(time, &info);
        if (height > 0.0f) {
            moveFromCollision(-push);
        }
        bool grounded = findGround();
        HitType = info.HitType;
        if (info.HitType != static_cast<eHitType>(3)) {
            if (!grounded || info.Inorm.Vector.Z > GroundNormal.Vector.Z) {
                GroundNormal = info.Inorm;
            }
            ASSERT(static_cast<unsigned int>(info.Stype) < eST_Num);
            if (info.HitType == static_cast<eHitType>(0) || info.HitType == static_cast<eHitType>(2)) {
                SurfaceType = info.Stype;
            } else {
                SurfaceType = eST_Rock_WipeOut;
            }
            if ((cWipeoutMotionState::OnGroundSec == 0.0f && animation == kAID_CC_CRUNCHCYCLE) || animation == kAID_F_FALLINGCYCLE ||
                animation == kAID_CT_CRUNCH2STRETCH) {
                playFallAnim();
                AirPredictor.land();
            }
            cWipeoutMotionState::InAirSec = 0.0f;
            cWipeoutMotionState::OnGroundSec += time;
        } else {
            if (cWipeoutMotionState::InAirSec > 0.1f) {
                if (animation == kAID_CC_CRUNCHCYCLE) {
                    RiderAnim->play(kAID_CT_CRUNCH2STRETCH, 0, kClipPoint_Start);
                    AirPredictor.startLaunchIntoAir();
                } else {
                    AirPredictor.updateTimes();
                }
                if (AirPredictor.getAirTimeLeft() > 0.1f && isSafeSurface(AirPredictor.getGuessLandSurface())) {
                    cAirPredictor& predictor = AirPredictor;
                    const t4Vector& landing = predictor.GuessLandVelocity;
                    const t4Vector& normal = predictor.GuessLandNormal;
                    float facing = Up * normal;
                    if (EA::Math::fAbs(cWipeoutMotionState::InputFlip) < 0.5f &&
                        EA::Math::fAbs(cWipeoutMotionState::InputRoll) < 0.5f) {
                        t4Vector ahead = !(landing - normal * (landing * normal));
                        float turn = Forward * ahead;
                        t4Vector torque = time * 250951.34f * Body.getM() * (Up % normal);
                        if (turn > 0.0f) {
                            torque += time * 125475.67f * Body.getM() * (Forward % ahead);
                        } else {
                            torque += time * -125475.67f * Body.getM() * (Forward % ahead);
                        }
                        Body.setL((1.0f - time * 3.3475056f) * Body.getL() + torque);
                        damped = false;
                        float spin = ~Body.getW();
                        if (facing > 0.9f && spin < 4.0f) {
                            AirCycle.clear();
                            RiderAnim->play(kAID_A_FALLRECOVER, 0, kClipPoint_Start);
                            setMotionState(MS_Air);
                            setControlState(CS_NaturalAir);
                            return;
                        }
                    }
                }
                cWipeoutMotionState::OnGroundSec = 0.0f;
            } else if (!grounded) {
                cWipeoutMotionState::OnGroundSec = 0.0f;
            } else {
                HitType = static_cast<eHitType>(0);
                cWipeoutMotionState::OnGroundSec += time;
            }
            cWipeoutMotionState::InAirSec += time;
        }
        if (grounded && cWipeoutMotionState::OnGroundSec > 0.25f && isSafeSurface(SurfaceType)) {
            float up = Forward * GroundNormal;
            if (GroundNormal.Vector.Z > 0.34906584f) {
                if (up > 0.75f) {
                    RiderAnim->play(kAID_CC_BUTTSLIDE, 0, kClipPoint_Start);
                } else if (up < -0.75f) {
                    RiderAnim->play(kAID_CC_FACESLIDE, 0, kClipPoint_Start);
                } else {
                    t4Vector torque = Forward % GroundNormal;
                    torque *= time * (up < 0.0f ? -400000.0f : 400000.0f) * Body.getM();
                    Body.setL(Body.getL() + torque);
                }
            }
        }
        if (cWipeoutMotionState::WipeoutSec > 0.5f && cWipeoutMotionState::OnGroundSec > 0.1f &&
            isSafeSurface(SurfaceType) && ~Body.getW() < 7.0f && GroundNormal.Vector.Z > 0.34906584f) {
            t4Vector toPath = !(IntersectPos - Position);
            if (EA::Math::fAbs(toPath * Forward) > 0.8f && Up * GroundNormal > 0.85f && updateGround() &&
                isSafeSurface(SurfaceType)) {
                if (isClipType(RiderAnim->CurrentAnimID, kAnimCategory_WCrunched)) {
                    RiderAnim->play(kAID_CT_CRUNCH2BASE, 0, kClipPoint_Start);
                } else {
                    RiderAnim->play(kAID_CT_STRETCH2BASE, 0, kClipPoint_Start);
                }
                setMotionState(MS_Ground);
                setControlState(CS_Cruise);
                return;
            }
        }
        t4Vector torque = time * 75285.4f * Body.getM() * cWipeoutMotionState::InputFlip * Side;
        torque += time * -125475.67f * Body.getM() * cWipeoutMotionState::InputRoll * Forward;
        if (damped) {
            Body.setL((1.0f - time * 3.3475056f) * Body.getL() + torque);
        } else {
            Body.setL(Body.getL() + torque);
        }
        if (cWipeoutMotionState::OnGroundSec >= 3.0f || cWipeoutMotionState::WipeoutSec > 7.0f) {
            if (FinishTime >= 0) {
                if (Forward * GroundNormal > 0.0f) {
                    RiderAnim->play(kAID_CC_BUTTSLIDE, 0, kClipPoint_Start);
                } else {
                    RiderAnim->play(kAID_CC_FACESLIDE, 0, kClipPoint_Start);
                }
                playGetUpAnim();
                return;
            }
            NormalDivergence = 1000000.0f;
        }
    }
    ASSERT(isClipType(RiderAnim->CurrentAnimID, kAnimCategory_WStretched) ||
           isClipType(RiderAnim->CurrentAnimID, kAnimCategory_WCrunched));
}

void cWipeOutMotion::loseFocus(int next)
{
}

// Gives the body the rider's mass and inertia, and returns the centre of them.
t4Vector cWipeOutMotion::setupMass()
{
    t4Vector centre;
    t3Matrix moi;
    float mass;
    getMassProperties(&SphereTree, mass, centre, moi.M[0]);
    moi *= 1.2f;
    t3Matrix inverse;
    inverse = moi;
    inverse.invert();
    Body.setM(mass);
    Body.setInvMOI(inverse * 0.8f);
    Body.updateImplicit();
    return centre;
}

// Starts the body off where the rider is, moving as he does, and turns the wipe-out's hit round.
void cWipeOutMotion::setupBody()
{
    tPose pose;
    // The centre has a name of its own, as in SSX Tricky.
    t4Vector centre = setupMass();
    pose.Q = Rotation;
    pose.P = centre;
    Body.Pose = pose;
    Body.setV(Velocity);
    Body.setW(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
    WipeOut.Reflect *= -1.0f;
    LastImpactNormal = WipeOut.Reflect;
    if (Body.pointVelocity(WipeOut.Pos) * WipeOut.Reflect < 0.0f) {
        Body.rigidImpact(0.15f, 0.0f, WipeOut.Pos, WipeOut.Reflect);
    }
}

// Moves the body on by a time: gravity, damping and (on the ground or just off it) a pull towards the path, then puts
// the rider on it.
void cWipeOutMotion::stepBody(float time, tIntersectInfo* info)
{
    t4Vector centre = setupMass();
    float damping = 0.5f;
    t4Vector force = t4Vector(0.0f, 0.0f, -1900.8359f / Body.getInvM(), 0.0f) - damping * Body.getP();
    t4Vector torque = t4Vector(0.0f, 0.0f, 0.0f, 0.0f) - damping * Body.getL();
    if (cWipeoutMotionState::InAirSec < 0.15f) {
        t4Vector toPath = PathPos - centre;
        toPath = !(toPath - GroundNormal * (toPath * GroundNormal));
        force += 600.0f / Body.getInvM() * toPath;
    }
    Body.stepMotion(time, force, torque);
    Body.updateImplicit();
    resolveBody(time, info);
    t4Vector offset =
        unrotate(Rotation, t4Vector(centre.Vector.X, centre.Vector.Y, centre.Vector.Z, 1.0f) - Position);
    Rotation = Body.Pose.Q;
    Position = Body.Pose.P - Rotation.xform(offset);
    Velocity = Body.Vel;
    Speed = ~Velocity;
    updateOrientationImplicit();
}

// Moves the body out of the ground and off the instances and riders it hits.
void cWipeOutMotion::resolveBody(float time, tIntersectInfo* result)
{
    SphereTree.setSphMask(kLyingSphereMask);
    result->HitType = static_cast<eHitType>(3);
    tWipeOutContact info;
    cWorldBoarder world(&SphereTree, false);
    float depth = terrainIntersect(&gCourseData, &world, &info, 0);
    if (depth > 0.0f) {
        t4Vector push = depth * info.Inorm;
        Body.move(push);
        SphereTree.ApplyOffset(push);
        t4Vector velocity = Body.pointVelocity(info.Ipos);
        if (velocity * info.Inorm < 0.0f) {
            addNormalDivergence(info.Inorm);
            rumbleOnHit(info.Ipos, Body.Vel, info.Inorm);
            float steep = EA::Math::fAbs(info.Inorm.Vector.Z);
            float elastic = 0.8f - steep * 0.7f;
            float friction = steep * 0.15f;
            if (~Body.Vel < 100.0f) {
                elastic = friction = 0.0f;
            }
            Body.rigidImpact(elastic, friction, info.Ipos, info.Inorm);
            Body.setP(tickKeep(0.95f) * Body.getP());
            Body.setL(tickKeep(0.95f) * Body.getL());
            *result = info;
        }
        t4Vector normal = info.Inorm;
        world.ignoreNormal(normal);
        depth = terrainIntersect(&gCourseData, &world, &info, 0);
        if (depth > 0.0f) {
            float along = info.Inorm * normal;
            if (along < 0.0f) {
                info.Inorm = !(info.Inorm - along * normal);
            }
            t4Vector push = depth * info.Inorm;
            Body.move(push);
            SphereTree.ApplyOffset(push);
            t4Vector velocity = Body.pointVelocity(info.Ipos);
            if (velocity * info.Inorm < 0.0f) {
                addNormalDivergence(info.Inorm);
                float steep = EA::Math::fAbs(info.Inorm.Vector.Z);
                float elastic = 0.8f - steep * 0.7f;
                float friction = steep * 0.15f;
                if (~Body.Vel < 100.0f) {
                    elastic = friction = 0.0f;
                }
                Body.rigidImpact(elastic, friction, info.Ipos, info.Inorm);
                Body.setP(tickKeep(0.95f) * Body.getP());
                Body.setL(tickKeep(0.95f) * Body.getL());
                *result = info;
            }
        }
    }
    world.testFrontOnly(1);
    depth = staticObjectIntersect(&gCourseData, &world, &info);
    if (depth > 0.0f) {
        info.Inorm = !(info.Inorm - info.Inorm * GroundNormal * GroundNormal);
        tInstanceRecord* inst = info.Inst;
        if (inst->IsSolid) {
            t4Vector push = depth * info.Inorm;
            Body.move(push);
            SphereTree.ApplyOffset(push);
        }
        if (Body.pointVelocity(info.Ipos) * info.Inorm < 0.0f) {
            tWipeOutHit collide;
            collide.Pos = info.Ipos;
            collide.Direct = !Body.Vel;
            collide.Reflect = info.Inorm;
            collide.Vel = ~Body.Vel;
            gCourseData.meetObject(*this, *inst, collide); // ONLINE: onInstanceCollide
            if (inst->IsSolid) {
                addNormalDivergence(info.Inorm);
                Body.rigidImpact(0.5f, 0.0f, info.Ipos, info.Inorm);
            }
            gpBXAudio->CollisionSound(this, inst);
        }
    }
    // ONLINE: other riders do nothing to a body here (hitRider is empty), and what rolls about is the course's own
    SphereTree.setSphMask(0xFFFFFFFF);
}

// Empty: nothing happens to a fallen rider's body here when he meets another rider.
void cWipeOutMotion::hitRider(cBoarder* other)
{
}

// Starts the animation for getting up. It depends on how he lies to the point he is to face; the rotation and the
// place are changed so that he doesn't jump.
void cWipeOutMotion::playGetUpAnim()
{
    const float limit = 0.70710677f;
    const tBlendedPose* body = &Model.Poses[kModelPart_Body];
    t4Vector pivot(body->Scale.Vector.X * body->Position, 0.0f);
    t4Vector before = Rotation.xform(pivot);
    t4Vector ahead = !(IntersectPos - Position);
    float aheadUp = Up * ahead;
    float aheadSide = Side * ahead;
    if (RiderAnim->CurrentAnimID == kAID_CC_FACESLIDE) {
        rotateOrientation(Side, 1.5707964f);
        if (aheadUp > limit) {
            RiderAnim->play(kAID_GU_FROMFACEFWD, 0, kClipPoint_Start);
        } else if (aheadSide > limit) {
            if (Entry->Goofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, 1.5707964f);
                RiderAnim->setHeadingOffset(0.0f);
                IsRidingFakie = 0;
            } else {
                rotateOrientation(Up, -1.5707964f);
                RiderAnim->setHeadingOffset(3.1415927f);
                IsRidingFakie = 1;
            }
            if (BoardKind == kBoard_Alpine) {
                RiderAnim->play(kAID_GU_FROMFACERIGHT2FAKIE, 0, kClipPoint_Start);
            } else {
                RiderAnim->IsFlipped = kTrue;
                RiderAnim->play(kAID_GU_FROMFACERIGHT, 0, kClipPoint_Start);
            }
        } else if (aheadUp < -limit) {
            rotateOrientation(Up, 3.1415927f);
            RiderAnim->play(kAID_GU_FROMFACEBWD, 0, kClipPoint_Start);
        } else {
            if (Entry->Goofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, -1.5707964f);
            } else {
                rotateOrientation(Up, 1.5707964f);
            }
            RiderAnim->play(kAID_GU_FROMFACERIGHT, 0, kClipPoint_Start);
        }
    } else {
        rotateOrientation(Side, -1.5707964f);
        if (aheadUp > limit) {
            rotateOrientation(Up, 3.1415927f);
            RiderAnim->play(kAID_CT_ROLLBWD2BASE, 0, kClipPoint_Start);
        } else if (aheadSide > limit) {
            if (Entry->Goofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, 1.5707964f);
                RiderAnim->setHeadingOffset(0.0f);
                IsRidingFakie = 0;
            } else {
                rotateOrientation(Up, -1.5707964f);
                RiderAnim->setHeadingOffset(3.1415927f);
                IsRidingFakie = 1;
            }
            if (BoardKind == kBoard_Alpine) {
                RiderAnim->play(kAID_GU_FROMBUTTRIGHT2FAKIE, 0, kClipPoint_Start);
            } else {
                RiderAnim->IsFlipped = kTrue;
                RiderAnim->play(kAID_GU_FROMBUTTRIGHT, 0, kClipPoint_Start);
            }
        } else if (aheadUp < -limit) {
            RiderAnim->play(kAID_GU_FROMBUTTFWD, 0, kClipPoint_Start);
        } else {
            if (Entry->Goofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, -1.5707964f);
            } else {
                rotateOrientation(Up, 1.5707964f);
            }
            RiderAnim->play(kAID_GU_FROMBUTTRIGHT, 0, kClipPoint_Start);
        }
    }
    unsigned int clip = RiderAnim->getClipCode();

    tAnimBankEntry* bank = gAnimBankMan.Entries + (clip & 0x3F);
    t4Vector moved(*ps2_ptr_cast<const t3Vector*>(bank->getClipData((clip & 0xFFFF) >> 6)), 0.0f);
    t4Vector after = Rotation.xform(moved);
    Position += before - after;
    setMotionState(MS_WipeoutRecover);
    setControlState(CS_WipeoutRecover);
}

// Starts the animation for the way he falls, by which way up he meets the ground.
void cWipeOutMotion::playFallAnim()
{
    bool crunched = gRiderSequenceInfo[RiderAnim->CurrentAnimID].AnimCategory == kAnimCategory_WCrunched;
    float along = Up * GroundNormal;
    if (along < -0.7f) {
        if (crunched) {
            RiderAnim->play(kAID_CI_HEAD, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_HEAD, 0, kClipPoint_Start);
        }
        return;
    }
    if (along > 0.7f) {
        if (crunched) {
            RiderAnim->play(kAID_CI_FEET, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_FEET, 0, kClipPoint_Start);
        }
        return;
    }
    along = Side * GroundNormal;
    if (along > 0.7f) {
        if (crunched) {
            RiderAnim->play(kAID_CI_LEFT, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_LEFT, 0, kClipPoint_Start);
        }
        return;
    }
    if (along < -0.7f) {
        if (crunched) {
            RiderAnim->play(kAID_CI_RIGHT, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_RIGHT, 0, kClipPoint_Start);
        }
        return;
    }
    along = Forward * GroundNormal;
    if (along > 0.0f) {
        if (crunched) {
            RiderAnim->play(kAID_CI_BUTT, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_BUTT, 0, kClipPoint_Start);
        }
    } else {
        if (crunched) {
            RiderAnim->play(kAID_CI_FACE, 0, kClipPoint_Start);
        } else {
            RiderAnim->play(kAID_I_FACE, 0, kClipPoint_Start);
        }
    }
}

// The snow's push on the body at a depth, like cGroundMotion::getSnowForce.
float cWipeOutMotion::getSnowForce(const tSurfData* surface, float depth, float depthSpeed)
{
    float force;
    if (depth > 0.0f) {
        force = -(surface->Gravity / 30.0f) * depth;
        if (depthSpeed > 0.0f) {
            force += -surface->PowderDamping * depthSpeed;
        }
    } else if (depth > -PowderDepth1G) {
        force = -surface->Gravity * depth / PowderDepth1G;
        force += -surface->PowderDamping * depthSpeed;
    } else {
        force = surface->Gravity * (1.0f - (depth + PowderDepth1G) / (PowderDepth3G - PowderDepth1G));
        if (depthSpeed < 0.0f) {
            force += -depthSpeed * 60.0f;
        } else {
            force += -surface->PowderDamping * depthSpeed;
        }
    }
    return force;
}

// Looks for the ground under the body, 400 either way along the old normal.
bool cWipeOutMotion::findGround()
{
    tIntersectInfo info;
    t4Vector reach = 400.0f * GroundNormal;
    const tBlendedPose* body = &Model.Poses[kModelPart_Body];
    t4Vector offset = Rotation.xform(t4Vector(body->Scale.Vector.X * body->Position, 0.0f));
    t4Vector centre = Position + offset - offset * GroundNormal * GroundNormal;
    cWorldLine line(centre - reach, centre + reach, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) < 0.0f) {
        GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
        SlipDir = !(Up - Up * GroundNormal * GroundNormal);
        DownHill = Up;
        HitType = static_cast<eHitType>(3);
        return false;
    } else {
        ASSERT(static_cast<unsigned int>(info.Stype) < eST_Num);
        SurfaceType = info.Stype;
        HitType = info.HitType;
        GroundNormal = info.Inorm;
        SlipDir = !(Up - Up * GroundNormal * GroundNormal);
        SnowOffset = (Position - info.Ipos) * GroundNormal;
        DownHill = getDownHill(GroundNormal, Up);
        SurfacePos = info.Ipos;
        return true;
    }
}

void cWipeOutRecoverMotion::gainFocus(int previous)
{
    updateGround();
    cWipeOutRecoverMotionState::Unknown08 = 0;
}

void cWipeOutRecoverMotion::loseFocus(int next)
{
    updateGround();
    cWipeOutRecoverMotionState::Unknown08 = 0;
}

// Descriptive name: makes it no rotation. An inline of the original, inferred: retail makes the zeros and the address again
// after the call, as after an inline function.
static inline tquat& identityRotation(tquat& q)
{
    q.set(1.0f, 0.0f, 0.0f, 0.0f);
    return q;
}

// Lets the rider slide on the ground while he gets up, and turns him to face down the course.
void cWipeOutRecoverMotion::resolve()
{
    const tSurfData* surface = getSurface(gApplication.getGame()->SnowCache, SurfaceType);
    float along = GroundNormal.Vector.Z * surface->Gravity;
    t4Vector accel(GroundNormal.Vector.X * along, GroundNormal.Vector.Y * along, along - surface->Gravity, 0.0f);
    Position += Velocity * TICK_DT;
    Velocity += accel * TICK_DT;
    Velocity *= tickKeep(0.98333335f);
    Speed = ~Velocity;
    updateGround();
    float offset = bracket(tickStep(-8.333333f), SnowOffset + PowderDepth1G, tickStep(8.333333f));
    Position -= GroundNormal * offset;
    SnowOffset -= offset;
    Velocity -= GroundNormal * (Velocity * GroundNormal);
    Speed = ~Velocity;
    tquat rotation;
    identityRotation(rotation);
    rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), GroundNormal);
    t4Vector ahead(0.0f, 1.0f, 0.0f, 0.0f);
    t4Vector facing = IntersectPos - Position;
    facing = !(facing - GroundNormal * (facing * GroundNormal));
    rotation.prerotateto(rotation.xform(ahead), facing);
    Rotation = slerp(Rotation, rotation, tickPart(1.0f / 12.0f));
    updateOrientationImplicit();
    SphereTree.setSphMask(gGetUpSphereMask);
    checkObjectCollisions();
    checkTerrainCollision();
    SphereTree.setSphMask(0xFFFFFFFF);
}

// Writes its state to a frame of the replay.

// The unit's small variables.
int kLyingSphereMask = 0x273C3;           // the spheres to test while he lies
} // namespace ssx::online::ssx1::ride
