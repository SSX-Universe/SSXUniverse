// Copied from SSX Tricky's decomp (ai/motion/wipeoutmotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "ai/boarderhandler.h"
#include "math/quat.h"
#include "intersect/worldboarder.h"
#include "intersect/worldline.h"
#include "math/eamath.h"
#include "ai/boarderground.h"
#include "intersect/riderspheretree.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cWipeOutMotion::gainFocus(int previous)
{
    setupBody();
    IsRidingFakie = Entry->IsGoofy && BoardKind == kBoard_Alpine;
    float heading = IsRidingFakie ? EA::Math::kPi : 0.0f;
    RiderAnim.setHeadingOffset(heading);
    RiderAnim.setIsFlipped(IsRidingFakie);
    RiderAnim.blendOutAll();
    InAirSec = 0.0f;
    WipeoutSec = 0.0f;
    OnGroundSec = 0.0f;
    WipeoutSurfaceType = SurfaceType;
    SurfaceType = eST_Rock_WipeOut;
    RailslideMode = kRSM_None;
    playFallAnim();
    cBoarder* rider = this;
    rider->Crouch.RateSlide(0.0f, 2.0f);
    rider->Brake.RateSlide(0.0f, 2.0f);
    rider->Lean.RateSlide(0.0f, 2.0f);
    rider->AnimLean.RateSlide(0.0f, 2.0f);
    rider->LeanOffset.RateSlide(0.0f, 2.0f);
    rider->AirCycle.RateSlide(0.0f, 2.0f);
    gpBXAudio->MuteBoardSounds(rider);
}

// Descriptive name: The rider's collision spheres tested while getting up.
extern unsigned int kGetUpSphereMask;

// Lets the rider fall, or slide on their back or belly, until they can get up.
void cWipeOutMotion::resolve()
{
    float time = TimeWarp * TICK_DT;
    WipeoutSec += time;
    int animation = RiderAnim.getCurrentAnimID(kSEQR_Body);
    // Lying on their back or belly they slide down the slope, slower and slower, until they can get up.
    if (animation == kAID_CC_BUTTSLIDE || animation == kAID_CC_FACESLIDE) {
        OnGroundSec += time;
        const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[SurfaceType];
        float along = GroundNormal.Vector.Z * surface->Gravity;
        t4Vector accel(GroundNormal.Vector.X * along, GroundNormal.Vector.Y * along, along - surface->Gravity, 0.0f);
        Position += Velocity * TICK_DT;
        Velocity += accel * TICK_DT;
        Velocity *= tickKeep(0.98333335f);
        float offset = bracket(tickStep(-8.333333f), SnowOffset + PowderDepth1G, tickStep(8.333333f));
        Position -= offset * GroundNormal;
        SnowOffset -= offset;
        Velocity -= GroundNormal * (Velocity * GroundNormal);
        if (!findGround() || GroundNormal.Vector.Z < 0.3f || !isLandableSurface(SurfaceType)) {
            RiderAnim.play(kAID_F_FALLINGCYCLE, 0, PLAY_FROM_START);
            Hit.Pos = Position;
            Hit.Direct = GroundNormal;
            Hit.Reflect = GroundNormal;
            Hit.Vel = ~Velocity;
            setupBody();
        }
        t4Vector side = GroundNormal % Forward;
        if (animation == kAID_CC_FACESLIDE) {
            side = -1.0f * side;
        }
        float sine = ~side;
        if (sine > 0.00001f) {
            side /= sine;
            if (sine > 0.99999f) {
                sine = 0.99999f;
            }
            float angle = -EA::Math::fASin(sine) * tickPart(1.0f / 12.0f);
            rotateOrientation(side, angle);
        }
        // Slow enough? The longer they lie, the higher the speed they get up at.
        float slow = OnGroundSec * 694.4444f + kph2cps(30.0f); // 25 km/h more a second
        slow = slow > kph2cps(80.0f) ? kph2cps(80.0f) : slow;
        if (sine < 0.1f && ~Velocity < slow && EA::Math::fAbs(Forward * GroundNormal) > 0.9f && updateGround()) {
            playGetUpAnim();
        } else {
            SphereTree.sphMask = kGetUpSphereMask;
            checkObjectCollisions();
            checkTerrainCollision();
            SphereTree.sphMask = 0xFFFFFFFF;
        }
        return;
    }
    // Otherwise the body tumbles freely.
    bool damped = true;
    t4Vector push;
    float height = (PowderDepth1G + 10.0f) * 0.5f * (GroundNormal.Vector.Z < 0.0f ? 0.0f : GroundNormal.Vector.Z);
    if (height <= 0.0f) {
        height = 0.0f;
    } else {
        push = height * GroundNormal;
        moveFromCollision(push);
    }
    tIntersectInfo info;
    stepBody(time, &info);
    if (height > 0.0f) {
        moveFromCollision(-1.0f * push);
    }
    bool grounded = findGround();
    HitType = info.HitType;
    if (info.HitType != kHITTYPE_NONE) {
        if (!grounded || info.Inorm.Vector.Z > GroundNormal.Vector.Z) {
            GroundNormal = info.Inorm;
        }
        if (info.HitType == kHITTYPE_TERRAIN || info.HitType == kHITTYPE_ANIMATED) {
            SurfaceType = info.Stype;
        } else {
            SurfaceType = eST_Rock_WipeOut;
        }
        if ((OnGroundSec == 0.0f && animation == kAID_CC_CRUNCHCYCLE) || animation == kAID_F_FALLINGCYCLE ||
            animation == kAID_CT_CRUNCH2STRETCH) {
            playFallAnim();
            AirPredictor.land();
        }
        InAirSec = 0.0f;
        OnGroundSec += time;
    } else {
        if (InAirSec > 0.1f) {
            if (animation == kAID_CC_CRUNCHCYCLE) {
                RiderAnim.play(kAID_CT_CRUNCH2STRETCH, 0, PLAY_FROM_START);
                AirPredictor.startLaunchIntoAir();
            } else {
                AirPredictor.updateTimes();
            }
            if (AirPredictor.getAirTimeLeft() > 0.1f && isLandableSurface(AirPredictor.getLandSurface())) {
                const t4Vector& landing = AirPredictor.GuessLandVelocity;
                const t4Vector& normal = AirPredictor.GuessLandNormal;
                float facing = Up * normal;
                if (EA::Math::fAbs(InputFlip) < 0.5f && EA::Math::fAbs(InputRoll) < 0.5f) {
                    // Left alone, they turn back onto their feet in a long flight and look along it; upright and calm again,
                    // they fly on as if nothing had happened.
                    t4Vector ahead = !(landing - landing * normal * normal);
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
                        RiderAnim.play(kAID_A_FALLRECOVER, 0, PLAY_FROM_START);
                        setMotionState(MS_Air);
                        setControlState(CS_NaturalAir);
                        return;
                    }
                }
            }
            OnGroundSec = 0.0f;
        } else if (!grounded) {
            OnGroundSec = 0.0f;
        } else {
            HitType = kHITTYPE_TERRAIN;
            OnGroundSec += time;
        }
        InAirSec += time;
    }
    // On the ground for a while: they lie down to slide, or turn until they can.
    if (grounded && OnGroundSec > 0.25f && isLandableSurface(SurfaceType)) {
        float up = Forward * GroundNormal;
        gpBXAudio->WipeoutSlideStart(this);
        if (GroundNormal.Vector.Z > 0.34906584f) { // the bits of deg2rad(20.0f), but compared with a normal's z
            if (up > 0.75f) {
                RiderAnim.play(kAID_CC_BUTTSLIDE, 0, PLAY_FROM_START);
            } else if (up < -0.75f) {
                RiderAnim.play(kAID_CC_FACESLIDE, 0, PLAY_FROM_START);
            } else {
                t4Vector torque = Forward % GroundNormal;
                torque *= time * (up < 0.0f ? -400000.0f : 400000.0f) * Body.getM();
                Body.setL(Body.getL() + torque);
            }
        }
    }
    // Or they land on their feet and ride on.
    if (WipeoutSec > 0.5f && OnGroundSec > 0.1f && isLandableSurface(SurfaceType) && ~Body.getW() < 7.0f
        && GroundNormal.Vector.Z > 0.34906584f) {
        t4Vector toPath = !(IntersectPos - Position);
        if (EA::Math::fAbs(toPath * Forward) > 0.8f && Up * GroundNormal > 0.85f && updateGround()
            && isLandableSurface(SurfaceType)) {
            if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_WCrunched) {
                RiderAnim.play(kAID_CT_CRUNCH2BASE, 0, PLAY_FROM_START);
            } else {
                RiderAnim.play(kAID_CT_STRETCH2BASE, 0, PLAY_FROM_START);
            }
            setMotionState(MS_Ground);
            setControlState(CS_Cruise);
            return;
        }
    }
    // The player can roll the body with the stick.
    t4Vector torque = time * 75285.4f * Body.getM() * InputFlip * Side;
    torque += time * -125475.67f * Body.getM() * InputRoll * Forward;
    if (damped) {
        Body.setL((1.0f - time * 3.3475056f) * Body.getL() + torque);
    } else {
        Body.setL(Body.getL() + torque);
    }
    // It takes too long: get up, or go back to the path (cBoarder::update does it when NormalDivergence is too high).
    if (OnGroundSec >= 3.0f || WipeoutSec > 7.0f) {
        if (FinishTime >= 0) {
            if (Forward * GroundNormal > 0.0f) {
                RiderAnim.play(kAID_CC_BUTTSLIDE, 0, PLAY_FROM_START);
            } else {
                RiderAnim.play(kAID_CC_FACESLIDE, 0, PLAY_FROM_START);
            }
            playGetUpAnim();
        } else {
            NormalDivergence = 1000000.0f;
        }
    }
}

void cWipeOutMotion::loseFocus(int next)
{
    gpBXAudio->WipeoutSlideEnd(this);
    if (next != MS_WipeoutRecover) {
        gpBXAudio->UnmuteBoardSounds(this);
    }
    endHighlight();
}

t4Vector cWipeOutMotion::setupMass()
{
    t4Vector centre;
    t3Matrix moi;
    float mass;
    getMassProperties(&SphereTree, mass, centre, moi.Array.M);
    moi *= 1.2f;
    t3Matrix inverse = moi;
    inverse.invert();
    Body.setM(mass);
    Body.setInvMOI(inverse * 0.8f);
    Body.updateImplicit();
    return centre;
}

// Makes the rider a body that tumbles freely, starting with their speed, and lets it bounce off what they hit.
void cWipeOutMotion::setupBody()
{
    tPose pose;
    t4Vector centre = setupMass();
    pose.Q = Rotation;
    pose.P = centre;
    Body.Pose = pose;
    Body.setV(Velocity);
    Body.setW(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
    Hit.Reflect *= -1.0f;
    LastImpactNormal = Hit.Reflect;
    if (Body.pointVelocity(Hit.Pos) * Hit.Reflect < 0.0f) {
        Body.rigidImpact(0.15f, 0.0f, Hit.Pos, Hit.Reflect);
    }
}

void cWipeOutMotion::stepBody(float time, tIntersectInfo* info)
{
    t4Vector centre = setupMass();
    float damping = 0.5f;
    t4Vector force = t4Vector(0.0f, 0.0f, -1900.8359f / Body.getInvM(), 0.0f) - damping * Body.getP();
    t4Vector torque = t4Vector(0.0f, 0.0f, 0.0f, 0.0f) - damping * Body.getL();
    if (InAirSec < 0.15f) {
        t4Vector toPath = PathPos - centre;
        toPath = !(toPath - GroundNormal * (toPath * GroundNormal));
        force += 600.0f / Body.getInvM() * toPath;
    }
    Body.stepMotion(time, force, torque);
    Body.updateImplicit();
    resolveBody(time, info);
    t4Vector offset =
        Rotation.invxform(t4Vector(centre.Vector.X, centre.Vector.Y, centre.Vector.Z, 1.0f) - Position);
    Rotation = Body.Pose.Q;
    Position = Body.Pose.P - Rotation.xform(offset);
    Velocity = Body.Vel;
    updateOrientationImplicit();
}

// Descriptive name: The rider's collision spheres tested while lying down.
extern int kLyingSphereMask;

// Moves the body out of the ground and off the instances it hits.
void cWipeOutMotion::resolveBody(float time, tIntersectInfo* result)
{
    SphereTree.setSphMask(kLyingSphereMask);
    result->HitType = kHITTYPE_NONE;
    // The ground.
    tIntersectInfo info;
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
        // Once more, as it can lie in a corner between two surfaces.
        t4Vector normal = info.Inorm;
        world.setIgnoredNormal(normal);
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
    // The course's instances.
    world.setFrontOnly(true);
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
            tCollideInfo collide;
            collide.Pos = info.Ipos;
            collide.Direct = !Body.Vel;
            collide.Reflect = info.Inorm;
            collide.Vel = ~Body.Vel;
            onInstanceCollide(inst, this, &collide, &info);
            if (inst->IsSolid) {
                addNormalDivergence(info.Inorm);
                Body.rigidImpact(0.5f, 0.0f, info.Ipos, info.Inorm);
            }
            gpBXAudio->CollisionSound(this, inst);
        }
    }
    SphereTree.sphMask = 0xFFFFFFFF;
}

// Starts the animation for getting up. It depends on how they lie to the point they are to face; the rotation and the
// place are changed so that they don't jump.
void cWipeOutMotion::playGetUpAnim()
{
    const float limit = 0.70710677f; // within 45 degrees
    t4Vector pivot(Model.Skeletons[Model.PartSkeletons[0]].getMiddle(), 0.0f);
    t4Vector before = Rotation.xform(pivot);
    t4Vector ahead = !(IntersectPos - Position);
    float upward = Up * ahead;
    float right = Side * ahead;
    if (RiderAnim.getCurrentAnimID(kSEQR_Body) == kAID_CC_FACESLIDE) {
        // From the belly.
        rotateOrientation(Side, EA::Math::kPi / 2.0f);
        if (upward > limit) {
            RiderAnim.play(kAID_GU_FROMFACEFWD, 0, PLAY_FROM_START);
        } else if (right > limit) {
            if (Entry->IsGoofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, EA::Math::kPi / 2.0f);
                RiderAnim.setHeadingOffset(0.0f);
                IsRidingFakie = 0;
            } else {
                rotateOrientation(Up, -EA::Math::kPi / 2.0f);
                RiderAnim.setHeadingOffset(EA::Math::kPi);
                IsRidingFakie = 1;
            }
            if (BoardKind == kBoard_Alpine) {
                RiderAnim.play(kAID_GU_FROMFACERIGHT2FAKIE, 0, PLAY_FROM_START);
            } else {
                RiderAnim.setIsFlipped(true);
                RiderAnim.play(kAID_GU_FROMFACERIGHT, 0, PLAY_FROM_START);
            }
        } else if (upward < -limit) {
            rotateOrientation(Up, EA::Math::kPi);
            RiderAnim.play(kAID_GU_FROMFACEBWD, 0, PLAY_FROM_START);
        } else {
            if (Entry->IsGoofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, -EA::Math::kPi / 2.0f);
            } else {
                rotateOrientation(Up, EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_GU_FROMFACERIGHT, 0, PLAY_FROM_START);
        }
    } else {
        // From the back.
        rotateOrientation(Side, -EA::Math::kPi / 2.0f);
        if (upward > limit) {
            rotateOrientation(Up, EA::Math::kPi);
            RiderAnim.play(kAID_CT_ROLLBWD2BASE, 0, PLAY_FROM_START);
        } else if (right > limit) {
            if (Entry->IsGoofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, EA::Math::kPi / 2.0f);
                RiderAnim.setHeadingOffset(0.0f);
                IsRidingFakie = 0;
            } else {
                rotateOrientation(Up, -EA::Math::kPi / 2.0f);
                RiderAnim.setHeadingOffset(EA::Math::kPi);
                IsRidingFakie = 1;
            }
            if (BoardKind == kBoard_Alpine) {
                RiderAnim.play(kAID_GU_FROMBUTTRIGHT2FAKIE, 0, PLAY_FROM_START);
            } else {
                RiderAnim.setIsFlipped(true);
                RiderAnim.play(kAID_GU_FROMBUTTRIGHT, 0, PLAY_FROM_START);
            }
        } else if (upward < -limit) {
            RiderAnim.play(kAID_GU_FROMBUTTFWD, 0, PLAY_FROM_START);
        } else {
            if (Entry->IsGoofy && BoardKind == kBoard_Alpine) {
                rotateOrientation(Up, -EA::Math::kPi / 2.0f);
            } else {
                rotateOrientation(Up, EA::Math::kPi / 2.0f);
            }
            RiderAnim.play(kAID_GU_FROMBUTTRIGHT, 0, PLAY_FROM_START);
        }
    }
    // The animation begins somewhere else in the body: move the rider so that it is where it was.
    t4Vector moved = RiderAnim.getCurrentAnimPosition(kSEQR_Body);
    t4Vector after = Rotation.xform(moved);
    Position += before - after;
    setMotionState(MS_WipeoutRecover);
    setControlState(CS_WipeoutRecover);
}

// Descriptive name: starts the first animation for a rider who is doubled up, and the second for one who is stretched out.
#define PLAY_FALL_ANIM(isCrunched, crunchedAnim, stretchedAnim)                                                        \
    if (isCrunched) {                                                                                                  \
        RiderAnim.play(crunchedAnim, 0, PLAY_FROM_START);                                                              \
    } else {                                                                                                           \
        RiderAnim.play(stretchedAnim, 0, PLAY_FROM_START);                                                             \
    }

void cWipeOutMotion::playFallAnim()
{
    int isCrunched = RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_WCrunched;
    float along = Up * GroundNormal;
    gpBXAudio->WipeoutHit(this);
    // By the side of the body that is towards the ground.
    if (along < -0.7f) {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_HEAD, kAID_I_HEAD);
        return;
    }
    if (along > 0.7f) {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_FEET, kAID_I_FEET);
        return;
    }
    along = Side * GroundNormal;
    if (along > 0.7f) {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_LEFT, kAID_I_LEFT);
        return;
    }
    if (along < -0.7f) {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_RIGHT, kAID_I_RIGHT);
        return;
    }
    along = Forward * GroundNormal;
    if (along > 0.0f) {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_BUTT, kAID_I_BUTT);
    } else {
        PLAY_FALL_ANIM(isCrunched, kAID_CI_FACE, kAID_I_FACE);
    }
}

// The snow's push on the body at a depth, like cGroundMotion::getSnowForce.
float cWipeOutMotion::getSnowForce(const tSurfData* surface, float depth, float depthSpeed)
{
    float force;
    if (depth > 0.0f) {
        force = -(surface->Gravity / kSnowForceDivisor) * depth;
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
    t4Vector offset = Rotation.xform(t4Vector(Model.Skeletons[Model.PartSkeletons[0]].getMiddle(), 0.0f));
    t4Vector centre = Position + offset - offset * GroundNormal * GroundNormal;
    cWorldLine line(centre - reach, centre + reach, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) < 0.0f) {
        GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
        SlipDir = !(Up - Up * GroundNormal * GroundNormal);
        DownHill = Up;
        HitType = kHITTYPE_NONE;
        return false;
    } else {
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
    Unknown08 = 0;
}

void cWipeOutRecoverMotion::loseFocus(int next)
{
    updateGround();
    Unknown08 = 0;
    gpBXAudio->UnmuteBoardSounds(this);
}

// Lets the rider slide on the ground while they get up, and turns them to face down the course.
void cWipeOutRecoverMotion::resolve()
{
    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[SurfaceType];
    float along = GroundNormal.Vector.Z * surface->Gravity;
    t4Vector accel(GroundNormal.Vector.X * along, GroundNormal.Vector.Y * along, along - surface->Gravity, 0.0f);
    Position += Velocity * TICK_DT;
    Velocity += accel * TICK_DT;
    Velocity *= tickKeep(0.98333335f);
    updateGround();
    float offset = bracket(tickStep(-8.333333f), SnowOffset + PowderDepth1G, tickStep(8.333333f));
    Position -= scaled(GroundNormal, offset);
    SnowOffset -= offset;
    Velocity -= GroundNormal * (Velocity * GroundNormal);
    tquat rotation;
    identity(rotation);
    rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), GroundNormal);
    t4Vector ahead(0.0f, 1.0f, 0.0f, 0.0f);
    t4Vector facing = IntersectPos - Position;
    facing = !(facing - GroundNormal * (facing * GroundNormal));
    rotation.prerotateto(rotation.xform(ahead), facing);
    Rotation = slerp(Rotation, rotation, tickPart(1.0f / 12.0f));
    updateOrientationImplicit();
    SphereTree.sphMask = kGetUpSphereMask;
    checkObjectCollisions();
    checkTerrainCollision();
    SphereTree.sphMask = 0xFFFFFFFF;
}

// The unit's initialised data. Order matters for the match.
unsigned int kGetUpSphereMask = 0xFC3; // the spheres to test while they get up
int kLyingSphereMask = 0x273C3;        // the spheres to test while they lie

} // namespace ssx::online::tricky::ride
