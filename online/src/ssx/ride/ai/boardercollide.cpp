// Copied from SSX (2000)'s decomp (ai/boardercollide.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/riderplayer.h"
#include "intersect/worldboarder.h"
#include "ai/computer.h"
#include "math/quat.h"
#include "intersect/intersect.h"
#include "object/rigidbody.h"
#include "ai/riderscore.h"
#include "ai/ridermetrix.h"
#include "main/gametable.h"
#include "outside.h"
#include <algorithm> // ONLINE

namespace ssx::online::ssx1::ride {
// The animation mixer at 0x20 of the player (ai/boarderanim).

// The tick of the race, from the AI manager (the game asked with its check).
static inline int getTick() { return gApplication.getGame()->AI->Tick; }
static inline float clampTurn(float value, float low, float high)
{
    return value < low ? low : (high < value ? high : value);
}
extern float kBumpSpins[5];

static inline float lerpByte(float low, float high, unsigned char value)
{
    return low + value * (high - low) * 0.003921569f;
}
// The rider against the others: the bodies are pushed apart and knock each other about, and a punch thrown at a
// rider within reach lands.
void cBoarder::checkOpponentCollisions()
{
    t4Vector direction;
    t4Vector position;
    t4Vector normal;
    cBoarder* other;
    tOpponentInfo* mine;
    tOpponentInfo* theirs;
    float mass;
    float otherMass;
    float impulse;
    if (cRace::Now->NoContact) { // ONLINE
        return;
    }
    // ONLINE: from everybody, not from the broad phase's list of those whose boxes touch
    for (int i = 0; i < gApplication.getGame()->AI->NumberOfRidersAllocated; i++) {
        other = gApplication.getGame()->getRider(i);
        if (other == this) {
            continue;
        }
        theirs = &other->Slots[AIIndex];
        mine = &Slots[other->AIIndex];
        if (!SphereTree.IsRiderCollision(other->SphereTree, direction, position)) {
            continue;
        }
        if (hasFinishedWaiting()) {
            if (!other->hasFinishedWaiting()) {
                other->moveFromCollision(direction);
                other->Position += direction;
            }
        } else if (other->hasFinishedWaiting()) {
            moveFromCollision(-direction);
            Position -= direction;
        } else {
            direction *= 0.55f;
            moveFromCollision(-direction);
            Position -= direction;
            other->moveFromCollision(direction);
            other->Position += direction;
        }
        if (mine->CollideTick <= getTick() - 3) {
            mine->CollideTick = getTick();
            theirs->CollideTick = getTick();
            mass = getMass();
            otherMass = other->getMass();
            if (hasFinishedWaiting()) {
                mass = 1e30f;
            }
            if (other->hasFinishedWaiting()) {
                otherMass = 1e30f;
            }
            normal = !direction;
            impulse = (other->Velocity * normal - Velocity * normal) / (mass + otherMass);
            int fell = doOpponentCollision(other, mine, normal, otherMass * impulse);
            int otherFell = other->doOpponentCollision(this, theirs, normal, -mass * impulse);
            if (otherFell && !fell) {
                mine->NumHits++;
                if (static_cast<unsigned int>(MotionState - MS_Wipeout) >= 2) {
                    awardKnockdown(other);
                    other->recordWipeout();
                }
            } else if (fell && !otherFell) {
                theirs->NumHits++;
                if (static_cast<unsigned int>(other->MotionState - MS_Wipeout) >= 2) {
                    other->awardKnockdown(this);
                    recordWipeout();
                }
            } else if (fell && otherFell) {
                other->flagEventBoostPowerUp(other->getScoring()->evWipeout(false));
                flagEventBoostPowerUp(getScoring()->evWipeout(false));
            }
            gpBXAudio->RiderCollision(this, other);
        }
    }

    int count = gApplication.getGame()->AI->NumberOfRidersAllocated;
    for (int i = 0; i < count; i++) {
        if (i == AIIndex) {
            continue;
        }
        other = gApplication.getGame()->getRider(i);
        mine = &Slots[i];
        theirs = &other->Slots[AIIndex];
        if (theirs->CollideTick == getTick()) {
            continue;
        }
        if (static_cast<unsigned int>(ExtraAnim - 2) >= 2) {
            continue;
        }
        float distance = theirs->XYDist;
        if (other->Elsewhere) { // ONLINE
            distance = std::max(distance, mine->shovedTo(getTick()));
        }
        if (Entry->Scale * 158.32506f < distance) {
            continue;
        }
        if (150.0f < EA::Math::fAbs(Position.Vector.Z - other->Position.Vector.Z)) {
            continue;
        }
        if (getTick() - 3 < mine->CollideTick) {
            continue;
        }
        if (!RiderAnim->isCurrentAnimEventSet(kClipPoint_Event3) ||
            RiderAnim->isCurrentAnimEventSet(kClipPoint_Event4)) {
            continue;
        }
        float angle = minradian(mine->Theta - Heading);
        if (ExtraAnim == kExtraAnim_PunchRight) {
            angle = -angle;
        }
        if (!(0.26043791f < angle && angle < 2.5065284f)) {
            continue;
        }
        t4Vector theirVelocity = other->Velocity;
        if (other->Elsewhere) { // ONLINE
            if (mine->ShovedTick < getTick() - 30) {
                mine->ShovedTick = getTick(), mine->ShovedVelocity = other->Velocity, mine->ShovedDown = false, mine->ShovedSpeed = 0.0f;
            }
            if (mine->ShovedDown) {
                continue;
            }
            theirVelocity = mine->ShovedVelocity;
        }
        mass = getMass();
        otherMass = other->getMass();
        normal = !(other->Position - Position);
        float reach = 108.58082f;
        if (gRoster.Mode == kGameModePracticeKnockdown) {
            reach = 249.59549f;
        }
        t4Vector push = 7.1016445f * normal;
        impulse = reach + push * (theirVelocity - Velocity) * mass / (mass + otherMass);
        if (impulse > 0.0f) {
            float strength = lerpByte(0.54663557f, 1.28656757f, Entry->Stats[kAbility_Collision]);
            if (other->Elsewhere) { // ONLINE: their own machine works out what it does to them
                cRace::Now->Blows.push_back({ AIIndex, other->AIIndex, impulse * strength, normal });
                float change = impulse * strength < 500.0f ? impulse * strength : 500.0f; // as doOpponentCollision has it
                t4Vector way = normal;
                if (other->MotionState != MS_Air) {
                    way = !(normal - other->GroundNormal * (normal * other->GroundNormal));
                }
                mine->ShovedVelocity += change * way;
                mine->ShovedDistance = distance, mine->ShovedAt = getTick(), mine->ShovedSpeed += change;
            }
            if (other->doOpponentCollision(this, theirs, normal, impulse * strength)) {
                mine->ShovedDown = true; // ONLINE
                awardKnockdown(other);
                other->recordWipeout();
            }
            gpBXAudio->Punch(this, other);
            gpBXAudio->SayPunch(other);
            theirs->CollideTick = getTick();
            mine->CollideTick = getTick();
            mine->NumHits++;
        }
    }
}

// One rider against another: pushes this one away, and by how hard knocks him down or makes him stumble.
int cBoarder::doOpponentCollision(cBoarder* other, tOpponentInfo* slot, const t4Vector& direction, float impulse)
{
    float turn = minradian(Heading - slot->Theta);
    float hardness = EA::Math::fAbs(impulse);
    if (impulse < 0.0f) {
        impulse = -500.0f < impulse ? impulse : -500.0f;
    } else {
        impulse = impulse < 500.0f ? impulse : 500.0f;
    }
    float into = (direction * GroundNormal) * impulse;
    if (Elsewhere) { // ONLINE: for who is moved by another machine there is only what comes of it for the one who did it
        if (static_cast<unsigned int>(MotionState - MS_Wipeout) < 2 || (MotionState == MS_Air && into > 0.0f)) {
            return 0;
        }
        return (gRoster.Mode == kGameModePracticeKnockdown ? 530.50287f : 721.13147f) < hardness || MotionState == MS_Railslide;
    }
    if (1000.0f < hardness && MotionState == MS_Ground && EA::Math::fAbs(turn) < 0.7853982f && into > 0.0f) {
        LaunchAmount = 1.0f;
        applyJumpPop(0.0f);
        setMotionState(MS_Air);
        setControlState(CS_NaturalAir);
        return 0;
    }
    t4Vector push;
    if (MotionState == MS_Air) {
        push = direction * impulse;
    } else {
        push = !(direction - GroundNormal * (direction * GroundNormal)) * impulse;
    }
    Velocity += push;
    Speed = ~Velocity;
    rumble(impulse * 0.0012f);
    if (static_cast<unsigned int>(MotionState - MS_Wipeout) < 2) {
        return 0;
    }
    if (MotionState == MS_Air && into > 0.0f) {
        hardness = 0.0f;
    }
    float limit = gRoster.Mode == kGameModePracticeKnockdown ? 530.50287f : 721.13147f;
    if (limit < hardness || MotionState == MS_Railslide) {
        tCollideInfo hit;
        hit.Pos = Position + direction * slot->XYDist;
        hit.Direct = !Velocity;
        hit.Reflect = direction;
        hit.Vel = impulse;
        startWipeout(&hit);
        return 1;
    }
    if (165.02005f < hardness) {
        doBump(direction, 0);
        gpBXAudio->SayBumped(this, impulse * 0.0012f);
    }
    return 0;
}

// ONLINE
bool cBoarder::isPunching()
{
    return Elsewhere ? ElsewherePunches : ExtraAnim == kExtraAnim_PunchLeft || ExtraAnim == kExtraAnim_PunchRight;
}

// Plays the stumble that fits the side the blow came from.
void cBoarder::doBump(const t4Vector& normal, int flag)
{
    if (ControlState != CS_Bump && !flag) {
        flagEventBoostPowerUp(-0.0150390398f);
    }
    if (ControlState == CS_Cruise || ControlState == CS_Prewind) {
        if (Forward * normal > 0.70710701f) {
            RiderAnim->play(kAID_B_FWD, 0, kClipPoint_Start);
        } else if (Forward * normal < -0.70710701f) {
            RiderAnim->play(kAID_B_BWD, 0, kClipPoint_Start);
        } else {
            float side = Side * normal;
            int isSlow = 0;
            if (Speed < 2500.0f) {
                isSlow = (_AIrand() & 1) ^ 1;
            }
            if (IsRidingFakie) {
                side = -side;
            }
            if (side < 0.0f) {
                if (isSlow) {
                    if (BoardKind == kBoard_Alpine) {
                        float spin = kBumpSpins[_AIrand() % 5];
                        Handler->setSpin(spin, 0.0f);
                    }
                    RiderAnim->play(kAID_B_TS2, 0, kClipPoint_Start);
                } else {
                    RiderAnim->play(kAID_B_TS, 0, kClipPoint_Start);
                }
            } else if (isSlow) {
                float spin = kBumpSpins[_AIrand() % 5];
                Handler->setSpin(spin, 0.0f);
                RiderAnim->play(kAID_B_HS2, 0, kClipPoint_Start);
            } else {
                RiderAnim->play(kAID_B_HS, 0, kClipPoint_Start);
            }
        }
        setControlState(CS_Bump);
    }
}

// Descriptive name: how fast a point of the body moves (SSX Tricky's cRollerNode::pointVelocity).
static inline t4Vector pointVelocity(const cRigidBody& body, const t4Vector& point)
{
    return body.Vel + body.AngVel % (point - body.Pose.P);
}
// Descriptive name: the dot product, in line (t3Vector's own operator is a call here).
static inline float dot3(const t3Vector& a, const t3Vector& c)
{
    return a.Vector.X * c.Vector.X + a.Vector.Y * c.Vector.Y + a.Vector.Z * c.Vector.Z;
}
// What the rider's body runs into: the course's objects without a surface type, and the other boxes of the broad phase
// that his box overlaps (bodies that roll, and nodes that test for themselves).
void cBoarder::checkObjectCollisions()
{
    {
        tIntersectInfo info;
        cWorldBoarder test(&SphereTree, true);
        test.testFrontOnly(1);
        float depth = staticObjectIntersect(&gCourseData, &test, &info);
        if (depth >= 0.0f) {
            if (MotionState == MS_Ground) {
                info.Inorm = !(info.Inorm - (info.Inorm * GroundNormal) * GroundNormal);
            }
            float speed = -info.Inorm * Velocity;
            tInstanceRecord* inst = info.Inst;
            tCollideInfo hit;
            hit.Pos = info.Ipos;
            hit.Direct = !Velocity;
            hit.Reflect = info.Inorm;
            hit.Vel = speed;
            gCourseData.meetObject(*this, *inst, hit); // ONLINE: onInstanceCollide
            if (inst->IsSolid) {
                doObjectCollision(inst, hit, info, depth);
            }
            gpBXAudio->CollisionSound(this, inst);
        }
    }
    // ONLINE: the moving objects whose boxes touch the rider's are among those, and those that roll about are pushed by the
    // course's own scripts (cCourseData::meetObject).
}

// Turns the rider a little towards the line of the surface he ran into.
void cBoarder::turnFromCollision(const tIntersectInfo& info)
{
    t4Vector across = !(Up % info.Inorm);
    t4Vector along = Up % across;
    float angle = EA::Math::fATan2(Forward * across, Forward * along);
    if (angle > 0.0f) {
        angle = clampTurn(1.9198622f - angle, 0.0f, 0.34906584f);
    } else {
        angle = clampTurn(-1.9198622f - angle, -0.34906584f, 0.0f);
    }
    if (angle != 0.0f) {
        rotateOrientation(Up, -angle);
    }
}

// The rider against an object of the course: pushed out of a fixed one, or sharing the speed with one that moves.
void cBoarder::doObjectCollision(tInstanceRecord* inst, const tCollideInfo& hit, const tIntersectInfo& info, float depth)
{
    if (ControlState == CS_ResetWait) {
        return;
    }
    float mass = inst->Mass;
    float elastic = inst->Elasticity;
    if (mass == 0.0f) {
        doBump(info.Inorm, 1);
        return;
    }
    addNormalDivergence(info.Inorm);
    float speed = -info.Inorm * Velocity;
    float impulse;
    if (inst->Rebounds) {
        t4Vector offset = depth * 1.1f * info.Inorm;
        Position += offset;
        moveFromCollision(offset);
        impulse = elastic * speed + speed;
        if (impulse < speed + 55.555553f) {
            impulse = speed + 55.555553f;
        }
        if (MotionState == MS_Ground) {
            turnFromCollision(info);
        }
    } else {
        float share = 1.0f / (getMass() / mass + 1.0f);
        float scaled = speed * share;
        float left = scaled * scaled - (1.0f - elastic) * share;
        if (left < 0.0f) {
            left = 0.0f;
        }
        impulse = EA::Math::fSqrt(left) - scaled;
    }
    rumble(speed * 0.0012f);
    Velocity += impulse * info.Inorm;
    Speed = ~Velocity;
    reactToCollision(hit, info.Inorm, impulse);
}

// Counts the changes of a direction: more the further the new one is from the old.
void cBoarder::addNormalDivergence(const t4Vector& direction)
{
    float dot = direction * LastImpactNormal;
    NormalDivergence += dot > 0.0f ? 1.0f - dot : 1.0f;
    LastImpactNormal = direction;
}

// Catches a rail ahead: from the angle of the board to it picks the way on, turns the rider round if need be, or
// drops him onto it as a wipeout.
void cBoarder::catchRail()
{
    tIntersectInfo info;
    t4Vector direction = !Velocity;
    if (!findRailCrossing(&gCourseData, Position, direction, &info)) {
        return;
    }
    if (direction * info.Inorm < 0.0f) {
        info.Inorm *= -1.0f;
    }
    t4Vector side = copyXAxis(BoardMatrix);
    if (BoardKind == kBoard_Alpine) {
        if (Entry->Goofy) {
            side = -side;
        }
    } else if (MotionState == MS_Air && IsRidingFakie) {
        side = -side;
    }
    t4Vector along = !(Up - info.Inorm * (info.Inorm * Up));
    t4Vector across = !(side - along * (along * side));
    t4Vector normal = along % across;
    float angle = EA::Math::fATan2(normal * info.Inorm, across * info.Inorm);
    int type;
    if (EA::Math::fAbs(angle) < 0.61086524f) {
        type = kRSM_Riding;
    } else if (2.5307274f < EA::Math::fAbs(angle)) {
        type = kRSM_Fakie;
    } else if (0.0f < angle) {
        type = kRSM_BS;
    } else {
        type = kRSM_FS;
    }
    bool isNew = static_cast<unsigned int>(RailslideMode - kRSM_FS) >= 2;
    float tolerance = 103.0f;
    if (isNew) {
        tolerance = 40.0f;
    }
    if (tolerance < info.Reach) { // ONLINE: SSX 3's rails are as thick as that
        tolerance = info.Reach;
    }
    t4Vector offset = info.Ipos - Position;
    float aside = offset * Side;
    if (tolerance < EA::Math::fAbs(aside)) {
        return;
    }
    float height = offset * Up;
    if (height < -30.0f) {
        return;
    }
    const t4Matrix& bone = DefaultBones[4];
    t4Vector foot = t4Vector(bone.Rows[3].Vector.X, bone.Rows[3].Vector.Y, bone.Rows[3].Vector.Z,
                             bone.Rows[3].Vector.W) -
                    Position;
    float reach = Up * foot + 30.0f;
    if (reach < height) {
        return;
    }
    SurfaceType = info.Stype;
    gpBXAudio->SetRailSurface(info.Stype); // ONLINE: noted, as the rest
    bool fall = false;
    bool catches = false;
    if (height < 60.0f && (along * Velocity < 0.0f || MotionState == MS_Ground)) {
        float first;
        float second;
        if (MotionState == MS_Air && !checkLanding(along, first, second)) {
            fall = true;
        } else {
            catches = true;
        }
    }
    if (!fall) {
        if (catches) {
            int flip = 0;
            if (MotionState == MS_Air && type == kRSM_Fakie) {
                flip = BoardKind != kBoard_Alpine || IsRidingFakie == Entry->Goofy;
            } else if (MotionState == MS_Ground && !isNew) {
                flip = 0;
                if (BoardKind == kBoard_Alpine ? IsRidingFakie != Entry->Goofy
                                   : IsRidingFakie != 0) {
                    flip = 1;
                }
            }
            if (flip) {
                IsRidingFakie ^= 1;
                float heading = 0.0f;
                if (IsRidingFakie) {
                    heading = 3.1415927f;
                }
                RiderAnim->setHeadingOffset(heading);
                rotateOrientation(Up, 3.1415927f);
                if (BoardKind == kBoard_Alpine) {
                    RiderAnim->changeHeadingOffset(-3.1415927f);
                } else {
                    RiderAnim->IsFlipped = IsRidingFakie ? kTrue : kFalse;
                }
            }
            RailslideMode = static_cast<eRailslideMode>(type);
            SurfaceType = info.Stype;
            flagEventBoostPowerUp(evLand(getScoring(), type, IsRidingFakie, 0));
            setMotionState(MS_Railslide);
            setControlState(CS_Railslide);
            return;
        }
        if (!(25.0f < height) || !(EA::Math::fAbs(aside) < 25.0f)) {
            return;
        }
    }
    SurfaceType = info.Stype;
    tCollideInfo hit;
    hit.Pos = info.Ipos;
    hit.Direct = !Velocity;
    hit.Reflect = hit.Direct;
    hit.Vel = Speed;
    startWipeout(&hit);
    flagEventBoostPowerUp(getScoring()->evWipeout(false));
}

// Pushes the rider out of the ground his body is in, and bounces him off it.
int cBoarder::checkTerrainCollision()
{
    tIntersectInfo info;
    cWorldBoarder test(&SphereTree, true);
    test.ignoreNormal(GroundNormal);
    float depth = terrainIntersect(&gCourseData, &test, &info, 0);
    if (depth > 0.0f) {
        float along = GroundNormal * info.Inorm;
        if (along < 0.0f) {
            info.Inorm = !(info.Inorm - along * GroundNormal);
        }
        addNormalDivergence(info.Inorm);
        t4Vector offset = 1.1f * info.Inorm * depth;
        moveFromCollision(offset);
        Position += offset;
        float speed = -info.Inorm * Velocity;
        if (speed < 0.0f) {
            return 0;
        }
        float bounce = speed * 0.5f;
        if (bounce < 55.555553f) {
            bounce = 55.555553f;
        }
        Velocity += (speed + bounce) * info.Inorm;
        Speed = ~Velocity;
        if (MotionState == MS_Ground) {
            turnFromCollision(info);
        }
        tCollideInfo hit;
        hit.Pos = info.Ipos;
        hit.Direct = !Velocity;
        hit.Reflect = info.Inorm;
        hit.Vel = speed;
        reactToCollision(hit, info.Inorm, bounce);
        if (info.Inst) {
            gpBXAudio->CollisionSound(this, info.Inst);
        }
        gpBXAudio->WallCollision(this);
        return 1;
    }
    return 0;
}

// A blow against a surface: counts it when he is slow in the air, and by how hard it is makes the rider fall or
// stumble.
void cBoarder::reactToCollision(const tCollideInfo& hit, const t4Vector& normal, float speed)
{
    float facing = Up * normal;
    float limit = facing * 833.33331f;
    if (MotionState == MS_Air && Speed < 833.33331f) {
        float z = normal.Vector.Z;
        AirBounceyFactor += (2.5f - facing) * (z < 0.2f ? 0.2f : z);
    }
    if (MotionState != MS_Wipeout) {
        if (limit + 1944.4443f < speed) {
            startWipeout(&hit);
            flagEventBoostPowerUp(getScoring()->evWipeout(false));
        } else if (limit < speed) {
            doBump(!(normal - Up * (normal * Up)), 0);
        }
    }
}

// Moves the spheres to the pose and the broad phase box to the spheres.
void cBoarder::updateCollideInfo()
{
    SphereTree.Update();
}

// Moves the spheres and the box by an offset.
void cBoarder::moveFromCollision(const t4Vector& offset)
{
    ASSERT(offset.w() == 0.0f);
    t4Vector move = offset;
    if (MotionState == MS_Ground) {
        float dot = offset * GroundNormal;
        if (dot < 0.0f) {
            move = offset + dot * GroundNormal;
        }
    }
    SphereTree.ApplyOffset(offset);
}

// Descriptive name of the class from the animation code.
void cAnimPlayer::changeHeadingOffset(float value)
{
    List.changeHeadingOffset(value);
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
float kBumpSpins[5] = { 0.0f, 3.1415927f, -3.1415927f, 6.2831855f, -6.2831855f };
} // namespace ssx::online::ssx1::ride
