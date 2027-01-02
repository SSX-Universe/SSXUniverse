// Copied from SSX Tricky's decomp (ai/boardercollide.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "intersect/intersect.h"
#include "intersect/worldboarder.h"
#include "main/gamedata.h"
#include "math/eamath.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"
#include <algorithm> // ONLINE

namespace ssx::online::tricky::ride {
// Descriptive name: The spins of which a hard bump gives a rider one at random.
extern const float kBumpSpins[5] = { 0.0f, EA::Math::kPi, -EA::Math::kPi, 2.0f * EA::Math::kPi, -2.0f * EA::Math::kPi };

// Descriptive name: the AI's frame counter (SSX 3's AITick).
static inline int getTick() { return cAppMan::TheAppMan->Game->AI->Tick; }

// Descriptive name: a value between two by a byte of the roster entry.
static inline float lerpByte(float from, float to, unsigned char amount)
{
    return from + (to - from) * amount * (1.0f / 255.0f);
}

// The hits between the riders: those who overlap are pushed apart and get each other's impulse, and a punch hits the
// others in front of the rider (SSX 3's cRider::checkOpponentCollisions).
void cBoarder::checkOpponentCollisions()
{
    t4Vector overlap;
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
    for (int i = 0; i < cAppMan::TheAppMan->Game->AI->NumberOfRidersAllocated; i++) {
        other = cAppMan::TheAppMan->Game->getRider(i);
        if (other != this) {
            theirs = &other->Slots[AIIndex];
            mine = &Slots[other->AIIndex];
            if (SphereTree.IsRiderCollision(other->SphereTree, overlap, position)) {
                // Push them apart. A rider who waits behind the finish line stays where they are.
                if (hasFinishedWaiting()) {
                    if (!other->hasFinishedWaiting()) {
                        other->moveFromCollision(overlap);
                        other->Position += overlap;
                    }
                } else if (other->hasFinishedWaiting()) {
                    moveFromCollision(-1.0f * overlap);
                    Position -= overlap;
                } else {
                    overlap *= 0.55f;
                    moveFromCollision(-1.0f * overlap);
                    Position -= overlap;
                    other->moveFromCollision(overlap);
                    other->Position += overlap;
                }
                // The same two riders hit each other again after three frames at the earliest.
                if (mine->CollideTick <= getTick() - 3) {
                    mine->CollideTick = getTick();
                    theirs->CollideTick = getTick();
                    mass = getMass();
                    otherMass = other->getMass();
                    if (hasFinishedWaiting()) {
                        mass = 1e30f; // nothing moves them
                    }
                    if (other->hasFinishedWaiting()) {
                        otherMass = 1e30f;
                    }
                    normal = !overlap;
                    impulse = (other->Velocity * normal - Velocity * normal) / (mass + otherMass);
                    bool fell = doOpponentCollision(other, mine, normal, otherMass * impulse);
                    bool otherFell = other->doOpponentCollision(this, theirs, normal, -mass * impulse);
                    if (otherFell && !fell) {
                        mine->NumKnockdowns++;
                        if (MotionState != MS_Wipeout && MotionState != MS_WipeoutRecover) {
                            awardKnockdown(other);
                            other->recordWipeout();
                        }
                    } else if (fell && !otherFell) {
                        theirs->NumKnockdowns++;
                        if (other->MotionState != MS_Wipeout && other->MotionState != MS_WipeoutRecover) {
                            other->awardKnockdown(this);
                            recordWipeout();
                        }
                    } else if (otherFell && fell) {
                        other->flagEventBoostPowerUp(other->RiderMetrix.evWipeout(0));
                        flagEventBoostPowerUp(RiderMetrix.evWipeout(0));
                        _AIrand(); // nothing uses the number, but the ones after it depend on the call
                    }
                }
            }
        }
    }

    // The punch: it can hit from the first mark in its animation to the second.
    int count = cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated;
    for (int i = 0; i < count; i++) {
        if (i == AIIndex) {
            continue;
        }
        mine = &Slots[i];
        other = cAppMan::TheAppMan->Game->getRider(i);
        theirs = &other->Slots[AIIndex];
        if (theirs->PunchTick < getTick() - 3 && RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch &&
            mine->PunchTick <= getTick() - 3 && RiderAnim.isCurrentAnimEventSet(1, kSEQR_Graft) &&
            !RiderAnim.isCurrentAnimEventSet(2, kSEQR_Graft)) {
            // Is the other one near enough, and in the direction of the punch?
            t4Vector toOther = other->RiderMatrix.getOffset() - RiderMatrix.getOffset();
            float height = toOther * RiderMatrix.getZAxis();
            if (EA::Math::fAbs(height) > 150.0f) {
                continue;
            }
            float distance = ~(toOther - height * RiderMatrix.getZAxis());
            if (other->Elsewhere) { // ONLINE
                distance = std::max(distance, mine->shovedTo(getTick()));
            }
            if (distance > 180.0f) {
                continue;
            }
            float angle = -EA::Math::fATan2(toOther * RiderMatrix.getXAxis(), toOther * RiderMatrix.getYAxis());
            if (EA::Math::fAbs(minradian(angle - PunchAngle)) < deg2rad(55)) {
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
                impulse = 108.58082f;
                mass = getMass();
                otherMass = other->getMass();
                normal = !(other->Position - Position);
                if (gGameData.Roster.getMode() == kGameModePracticeKnockdown) {
                    impulse = 250.59537f;
                }
                t4Vector push = 6.6016498f * normal;
                impulse += push * (theirVelocity - Velocity) * mass / (mass + otherMass);
                if (impulse > 0.0f) {
                    float strength = lerpByte(0.54663557f, 1.2865676f, Entry->Stats[kAbility_Collision]);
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
                    SayPunch(gpBXAudio, other);
                    mine->NumKnockdowns++;
                    theirs->PunchTick = getTick();
                    mine->PunchTick = getTick();
                }
            }
        }
    }
}

// ONLINE
bool cBoarder::isPunching()
{
    return Elsewhere ? ElsewherePunches : RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch;
}

// Gives the rider an impulse from another one; returns whether it threw them (SSX 3's cRider::doOpponentCollision).
bool cBoarder::doOpponentCollision(cBoarder* other, tOpponentInfo* slot, const t4Vector& direction, float impulse)
{
    float angle = minradian(Heading - slot->Theta);
    float hardness = EA::Math::fAbs(impulse);
    if (impulse < 0.0f) {
        impulse = -500.0f < impulse ? impulse : -500.0f;
    } else {
        impulse = impulse < 500.0f ? impulse : 500.0f;
    }
    float up = direction * GroundNormal * impulse;
    if (Elsewhere) { // ONLINE: for who is moved by another machine there is only what comes of it for the one who did it
        if (MotionState == MS_Wipeout || MotionState == MS_WipeoutRecover || (MotionState == MS_Air && up > 0.0f)) {
            return false;
        }
        float hard = gGameData.Roster.Mode == kGameModePracticeKnockdown ? 530.50287f : 733.9661f;
        if (hard < hardness || MotionState == MS_Railslide) {
            flagEventKnockdown(other);
            SayKnockdown(gpBXAudio, this, other);
            return true;
        }
        return false;
    }
    // A hard hit along the way the rider goes, from ahead or behind, throws them into the air.
    if (hardness > 1000.0f && MotionState == MS_Ground && EA::Math::fAbs(angle) < deg2rad(45) && up > 0.0f) {
        LaunchAmount = 1.0f;
        applyJumpPop(0.0f);
        setMotionState(MS_Air);
        setControlState(CS_NaturalAir);
        return false;
    }

    t4Vector change;
    if (MotionState == MS_Air) {
        change = impulse * direction;
    } else {
        change = impulse * !(direction - GroundNormal * (direction * GroundNormal));
    }
    Velocity += change;
    rumble(impulse * 0.0012f);
    if (MotionState == MS_Wipeout || MotionState == MS_WipeoutRecover) {
        return false;
    }
    if (MotionState == MS_Air && up > 0.0f) {
        hardness = 0.0f;
    }
    float limit = 733.9661f;
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown) { // they fall more easily
        limit = 530.50287f;
    }
    // Then by how hard it was: a fall, a bump, or nothing. On a rail every hit is a fall.
    if (limit < hardness || MotionState == MS_Railslide) {
        tCollideInfo hit;
        hit.Pos = Position + direction * slot->XYDist;
        hit.Direct = !Velocity;
        hit.Reflect = direction;
        hit.Vel = impulse;
        flagEventWipeout(hit);
        flagEventKnockdown(other);
        PlayBumpSpeech(gpBXAudio, other, this, !other->isPunching(), 1);
        SayKnockdown(gpBXAudio, this, other);
        return true;
    }
    if (hardness > 167.31738f) {
        doBump(direction, 0);
        if (other->isPunching()) {
            flagEventHardBump(other);
            PlayBumpSpeech(gpBXAudio, other, this, 0, 0);
        } else {
            flagEventBump(other);
            PlayBumpSpeech(gpBXAudio, other, this, 1, 0);
        }
    }
    return false;
}

// Shakes a rider who touches something too softly to fall: the animation goes by the side the surface is on
// (SSX 3's cRider::doBump). It costs some boost, unless isObject is set.
void cBoarder::doBump(const t4Vector& normal, int isObject)
{
    if (ControlState != CS_Bump && !isObject) {
        flagEventBoostPowerUp(-0.02001444f);
    }
    if (ControlState != CS_Cruise && ControlState != CS_Prewind) {
        return;
    }

    int spun = 0;
    float ahead = Forward * normal;
    if (ahead > 0.707107f) {
        RiderAnim.play(kAID_B_BWD, 0, PLAY_FROM_START);
    } else if (ahead < -0.707107f) {
        RiderAnim.play(kAID_B_FWD, 0, PLAY_FROM_START);
    } else {
        float speed = normal * Velocity;
        float side = Side * normal;
        if (speed < kph2cps(40) && ~Velocity > kph2cps(50)) {
            spun = 1;
        }
        if (IsRidingFakie) {
            side = -side;
        }
        if (side < 0.0f) {
            if (spun) {
                Handler->setSpin(kBumpSpins[_AIrand() % 5], 0.0f);
                RiderAnim.play(kAID_B_TS2, 0, PLAY_FROM_START);
            } else {
                RiderAnim.play(kAID_B_TS, 0, PLAY_FROM_START);
            }
        } else if (spun) {
            Handler->setSpin(kBumpSpins[_AIrand() % 5], 0.0f);
            RiderAnim.play(kAID_B_HS2, 0, PLAY_FROM_START);
        } else {
            RiderAnim.play(kAID_B_HS, 0, PLAY_FROM_START);
        }
    }
    SayBumped(gpBXAudio, this, spun);
    setControlState(CS_Bump);
}

// Tests the rider against the instances and against the nodes their box overlaps, rollers included, and reacts to the
// hits (SSX 3's cRider::checkObjectCollisions).
void cBoarder::checkObjectCollisions()
{
    // The course's instances.
    {
        tIntersectInfo info;
        cWorldBoarder test(&SphereTree, true);
        test.setFrontOnly(true);
        float depth = staticObjectIntersect(&gCourseData, &test, &info);
        if (depth >= 0.0f) {
            if (MotionState == MS_Ground) {
                info.Inorm = !(info.Inorm - info.Inorm * GroundNormal * GroundNormal);
            }
            float speed = -1.0f * info.Inorm * Velocity;
            tInstanceRecord* inst = info.Inst;
            tCollideInfo hit;
            hit.Pos = info.Ipos;
            hit.Direct = !Velocity;
            hit.Reflect = info.Inorm;
            hit.Vel = speed;
            onInstanceCollide(inst, this, &hit, &info);
            if (inst->IsSolid) {
                doObjectCollision(inst, hit, info, depth);
            }
            gpBXAudio->CollisionSound(this, inst);
        }
    }

    // ONLINE: the moving objects whose boxes touch the rider's are among those, and those that roll about are pushed by the
    // course's own things (online::CourseLife).
}

// Turns the rider away from the surface they hit, by at most 20 degrees (SSX 3's cRider::turnFromCollision).
void cBoarder::turnFromCollision(const t4Vector& normal)
{
    t4Vector side = !(Up % normal);
    t4Vector forward = Up % side;
    float x = Forward * forward;
    float y = Forward * side;
    float angle = EA::Math::fATan2(y, x);
    float turn;
    if (angle > 0.0f) {
        turn = bracket(0.0f, deg2rad(110) - angle, deg2rad(20));
    } else {
        turn = bracket(deg2rad(-20), deg2rad(-110) - angle, 0.0f);
    }
    if (turn != 0.0f) {
        rotateOrientation(Up, -turn);
    }
}

// Reacts to hitting an instance: pushes the rider out and works out how much speed the hit gives back from the
// instance's mass and elasticity (SSX 3's cRider::doObjectCollision).
void cBoarder::doObjectCollision(tInstanceRecord* inst, const tCollideInfo& hit, const tIntersectInfo& info,
                             float depth)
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
    float impulse;
    float speed = -1.0f * info.Inorm * Velocity;
    if (inst->Rebounds) {
        t4Vector offset = depth * 1.1f * info.Inorm;
        Position += offset;
        moveFromCollision(offset);
        impulse = elastic * speed + speed;
        if (impulse < speed + kph2cps(2)) {
            impulse = speed + kph2cps(2);
        }
        if (MotionState == MS_Ground) {
            turnFromCollision(info.Inorm);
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
    reactToCollision(hit, info.Inorm, impulse);
}

void cBoarder::addNormalDivergence(const t4Vector& vector)
{
    float change = vector * LastImpactNormal;
    float total = NormalDivergence;
    NormalDivergence = total + (change > 0.0f ? 1.0f - change : 1.0f);
    LastImpactNormal = vector;
}

// Descriptive names: the larger and the smaller of two, as in cGroundMotion::getBoostForce.
static inline float most(const float& a, const float& b)
{
    return a < b ? b : a;
}

static inline float least(const float& a, const float& b)
{
    return a < b ? a : b;
}

// ONLINE: whether a rail that lets boards be further off is near enough to any part of this one: SSX 3's cRider::isRailLandSuccess and
// isRailBoardIntersect, for its rails, many of which are trunks and pipes that are wider than any of this game's.
static bool reachesRail(const t4Vector& position, const t4Vector& side, const t4Vector& direction, const tIntersectInfo& info, float tolScale)
{
    if (info.Reach <= 0.0f || (info.Ipos - position) * direction < -0.2f) {
        return false;
    }
    float tolerance = info.Reach * (tolScale + (1.0f - tolScale) * 0.6f);
    float reach = tolScale * 170.0f + (1.0f - tolScale) * 100.0f - tolerance;
    float along = bracket(-reach, side * (info.Ipos - position), reach);
    t4Vector away = position + along * side - info.Ipos;
    if (~away <= tolerance) {
        return true;
    }
    // Where the board and the rail are nearest to each other.
    float dot = info.Inorm * side;
    float denom = 1.0f - dot * dot;
    if (denom < 0.001f) {
        return false;
    }
    t4Vector offset = position - info.Ipos;
    along = bracket(-reach, (offset * (info.Inorm * dot - side)) / denom, reach);
    t4Vector point = position + along * side;
    tIntersectInfo hit;
    if (!splineIntersect(&gCourseData, point, direction, &hit)) {
        return false;
    }
    away = point - hit.Ipos;
    return ~away <= tolerance;
}

// Puts the rider on a rail when their board is near enough to one (SSX 3's cRider::checkRailBoardCollisions).
void cBoarder::checkRailBoardCollisions()
{
    tIntersectInfo info;
    t4Vector direction = !Velocity;
    const t4Vector& position = BoardMatrix.getOffset();
    const t4Vector& side = BoardMatrix.getXAxis();
    const t4Vector& front = BoardMatrix.getYAxis();
    const t4Vector& up = BoardMatrix.getZAxis();
    if (!splineIntersect(&gCourseData, position, direction, &info)) {
        return;
    }
    if (direction * info.Inorm < 0.0f) {
        info.Inorm *= -1.0f;
    }
    t4Vector offset = info.Ipos - position;
    offset += front * -30.0f;
    bool canLand = true;
    bool reaches = reachesRail(position, side, direction, info, RailBoardTolScale.X); // ONLINE
    if (offset * direction < -0.2f && !reaches) {
        canLand = false;
    } else if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab ||
               RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak ||
               RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber) {
        // Not in the middle of a trick: its animation has to be past its fourth mark.
        if (!RiderAnim.isCurrentAnimEventSet(4, kSEQR_Body)) {
            canLand = false;
        }
    }
    if (!canLand) {
        return;
    }
    // Near enough? RailBoardTolScale goes between the narrow limits (0) and the wide ones (1).
    float amount = RailBoardTolScale.X;
    float x = side * offset;
    float y = front * offset;
    float z = up * offset;
    float maxX = amount * 150.0f + (1.0f - amount) * 80.0f;
    float maxY = amount * 50.0f + (1.0f - amount) * 50.0f;
    float maxZ = amount * 50.0f + (1.0f - amount) * 30.0f;
    if (reaches || (EA::Math::fAbs(x) < maxX * 0.9f && EA::Math::fAbs(y) < maxY * 0.9f && EA::Math::fAbs(z) < maxZ * 0.9f)) {
        float along = Velocity * info.Inorm;
        float speed = most(kph2cps(20), along);
        speed = least(speed, ~Velocity);
        Velocity = speed * info.Inorm;
        Velocity.Vector.Z *= 0.1f;
        // How the board lies on the rail: along it, along it backwards, or across it.
        float across = side * info.Inorm;
        float height = up * info.Inorm;
        float angle = EA::Math::fATan2(height, across);
        if (EA::Math::fAbs(angle) > deg2rad(150)) {
            RailslideMode = kRSM_Fakie;
        } else if (angle < deg2rad(-30)) {
            RailslideMode = kRSM_BS;
        } else if (angle > deg2rad(30)) {
            RailslideMode = kRSM_FS;
        } else {
            RailslideMode = kRSM_Riding;
        }
        gpBXAudio->note(kHeard_Rail, this, 0.0f, info.Stype); // ONLINE: SetRailSurface
        SurfaceType = info.Stype;
        flagEventBoostPowerUp(RiderMetrix.evLand(RailslideMode, IsRidingFakie, 0));
        setMotionState(MS_Railslide);
        setControlState(CS_Railslide);
    }
}

// Tests the rider's collision spheres against the terrain and pushes them out of it: whether they hit it.
bool cBoarder::checkTerrainCollision()
{
    tIntersectInfo info;
    cWorldBoarder test(&SphereTree, true);
    test.setIgnoredNormal(GroundNormal);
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
        float speed = -1.0f * info.Inorm * Velocity;
        if (!(speed < 0.0f)) {
            float bounce = speed * 0.5f;
            if (bounce < kph2cps(2)) {
                bounce = kph2cps(2);
            }
            Velocity += (speed + bounce) * info.Inorm;
            if (MotionState == MS_Ground) {
                turnFromCollision(info.Inorm);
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
            return true;
        }
    }
    return false;
}

// Decides what a hit does to the rider: a fall, a bump or nothing (SSX 3's cRider::reactToCollision).
void cBoarder::reactToCollision(const tCollideInfo& hit, const t4Vector& normal, float speed)
{
    t4Vector up = getRow(RiderMatrix, 2);
    float facing = up * normal;
    float limit = facing * kph2cps(30);
    if (MotionState == MS_Air && ~Velocity < kph2cps(30)) {
        AirBounceyFactor += (2.5f - facing) * (normal.Vector.Z < 0.2f ? 0.2f : normal.Vector.Z);
    }
    if (MotionState == MS_Wipeout) {
        return;
    }
    if (limit + kph2cps(70) < speed) {
        flagEventWipeout(hit);
        flagEventBoostPowerUp(RiderMetrix.evWipeout(0));
    } else if (!(facing > 0.0f && MotionState == MS_Air)) {
        if (limit < speed) {
            t4Vector flat = !(normal - (normal * up) * up);
            doBump(flat, 0);
        }
    }
}

void cBoarder::updateCollideInfo()
{
    SphereTree.Update();
    SphereTree.GetBoundBox(reinterpret_cast<tBoundBox&>(BoxCorners));
}

// Moves the rider's collision spheres and box (SSX 3's cRider::moveFromCollision).
void cBoarder::moveFromCollision(const t4Vector& offset)
{
    t4Vector move = offset; // worked out, but the moves below use offset
    if (MotionState == MS_Ground) {
        float depth = offset * GroundNormal;
        if (depth < 0.0f) {
            move = offset + depth * GroundNormal;
        }
    }
    SphereTree.ApplyOffset(offset);
    static_cast<t4Vector&>(BoxCorners[0]) += offset;
    static_cast<t4Vector&>(BoxCorners[1]) += offset;
}

} // namespace ssx::online::tricky::ride
