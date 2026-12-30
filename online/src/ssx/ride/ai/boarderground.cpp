// Copied from SSX (2000)'s decomp (ai/boarderground.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/riderplayer.h"
#include "intersect/worldboarder.h"
#include "ai/computer.h"
#include "math/quat.h"
#include "ai/riderscore.h"
#include "math/eamath.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "ai/boarderground.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
static inline bool isClipType(int clip, int type) { return gRiderSequenceInfo[clip].AnimCategory == type; }
// Descriptive name: whether a rider can land on the surface.
static inline bool isLandable(int surface)
{
    return surface != 6 && surface != eST_Rock_Surface && surface != eST_Rock_WipeOut;
}

// Descriptive names: a place and a velocity, or how fast the two change.
struct tFlight {
    tFlight() {}
    tFlight(const t4Vector& place, const t4Vector& velocity) : Place(place), Velocity(velocity) {}
    tFlight operator+(const tFlight& other) const { return tFlight(Place + other.Place, Velocity + other.Velocity); }
    tFlight operator*(float scale) const { return tFlight(Place * scale, Velocity * scale); }
    tFlight operator/(float divisor) const { return tFlight(Place / divisor, Velocity / divisor); }

    /* 0x00 */ t4Vector Place;
    /* 0x10 */ t4Vector Velocity;
};

// Descriptive name: the change of a rider in the air. Drag on the horizontal velocity, and a weaker gravity while
// rising (what SSX 3's cAirPredictor::simOneTick does in one step).
static inline void getChange(const tFlight& flight, tFlight& change)
{
    float gravity = -1900.83594f;
    if (flight.Velocity.Vector.Z > 0.0f) {
        gravity = -850.241394f;
    }
    t4Vector fall(0.0f, 0.0f, gravity * airGravity(), 0.0f); // ONLINE
    t4Vector drag(flight.Velocity.Vector.X * -0.200024784f, flight.Velocity.Vector.Y * -0.200024784f, 0.0f, 0.0f);
    change.Place = flight.Velocity;
    change.Velocity = fall + drag;
}

// The operator* of math/matrix.h writing straight into its destination: retail has no copy after the product.
static inline void multiplyInto(t4vect& result, const t4Matrix& m, const t4Vector& v)
{
    result = t4Matrix::ps2Combine(m.Rows, v); // PORT
}
// Descriptive name: the angles in radians.
static inline t3Vector anglesOf(const tJointAngles* pose)
{
    return t3Vector(pose->X * (6.2831855f / 16384.0f), pose->Y * (6.2831855f / 16384.0f),
                    pose->Z * (6.2831855f / 16384.0f));
}

// Into the air: with what the prewind has if he was about to jump, or else just off the edge.
void cBoarder::leaveGround()
{
    setMotionState(MS_Air);
    if (ControlState == CS_Jump) {
        applyJumpPop(0.0f);
        releaseJump();
    } else {
        LaunchAmount = Crouch.X;
        applyJumpPop(0.0f);
        setControlState(CS_NaturalAir);
    }
}

// Makes the rider jump, by how much of the crouch he has let go of (SSX 3's cRider::applyJumpPop). At the top of a
// steep wall it sends him up along the wall as well.
// behaviour_diff: the two extra loads are the roster entry read again after the speed is stored; same behaviour.
void cBoarder::applyJumpPop(float minimum)
{
    float strength = Entry->Stats[kAbility_JumpPop] * 0.78700274f * 0.003921569f +
                     0.09851468f;
    float released = LaunchAmount - Crouch.X;
    float pop = released < 0.0f ? 0.0f : released;
    pop *= pop * strength;
    if (Speed < 993.4801f) {
        pop *= Speed * 0.88093346f + 24.678448f;
    } else {
        pop *= 899.86835f;
    }
    if (pop < minimum) {
        pop = minimum;
    }
    int isPipe = 0;
    if (MotionState == MS_Railslide) {
        Velocity += Up * pop;
    } else {
        float cosMin = fCos(0.87266463f);
        float cosMax = fCos(1.2217305f);
        float steep = (GroundNormal.Vector.Z - cosMin) * (1.0f / (cosMax - cosMin));
        if (SlipDir.Vector.Z < 0.0f || steep < 0.0f || Velocity.Vector.Z < 0.0f) {
            t4Vector normal = !(GroundNormal + SlipDir * 0.2f);
            Velocity += normal * pop;
        } else {
            t4Vector across = !t4Vector(GroundNormal.Vector.X, GroundNormal.Vector.Y, 0.0f, 0.0f);
            t4Vector slip = !(SlipDir - (SlipDir * across) * across);
            float sinMin = fSin(0.0f);
            float sinMax = fSin(0.34906584f);
            float blend = steep * (slip.Vector.Z - sinMin) * (1.0f / (sinMax - sinMin));
            blend = bracket(0.0f, blend, 0.9f);
            isPipe = 1;
            float rest = 1.0f - blend;
            t4Vector normal = !(rest * GroundNormal + blend * slip);
            Velocity = (rest * Velocity + (blend * Speed) * slip) * 0.5f + normal * pop;
        }
    }
    Speed = ~Velocity;
    ASSERT(isPipe >= 0);
    flagEventBoostPowerUp(getScoring()->evTakeoff(IsRidingFakie != Entry->Goofy,
                                              RailslideMode, isPipe, 0));
}

// The steepest way down along a surface whose normal is v, or the fallback when it is level.
t4Vector getDownHill(const t4Vector& v, const t4Vector& fallback)
{
    t4Vector axis = v % t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
    float length = ~axis;
    if (length > 0.0001f) {
        axis /= length;
        return v % axis;
    }
    return fallback;
}

// Finds the surface under the board: its type, normal and height, and the axes along it. False in the air.
bool cBoarder::updateGround()
{
    tIntersectInfo info;
    t4Vector start = Position + (Entry->Scale * LeanOffset.X) * DigDir;
    t4Vector lower = start + -100.0f * GroundNormal;
    t4Vector upper = start + 200.0f * GroundNormal;
    cWorldLine line(lower, upper, 0.5f, kIntPrecision_High);
    if (terrainIntersect(&gCourseData, &line, &info, &GroundHint) < 0.0f) {
        GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
        SlipDir = !(Forward - (Forward * GroundNormal) * GroundNormal);
        DigDir = GroundNormal % SlipDir;
        DownHill = Forward;
        HitType = static_cast<eHitType>(3);
        return false;
    }
    ASSERT(static_cast<unsigned int>(info.Stype) < eST_Num);
    if (SurfaceType != info.Stype) {
        SurfaceType = info.Stype;
        SurfaceChanged = 0x80000001;
    } else if (SurfaceChanged >= 0) {
        SurfaceChanged = 0;
    }
    GroundNormal = info.Inorm;
    SurfacePos = info.Ipos;
    SlipDir = !(Forward - (Forward * GroundNormal) * GroundNormal);
    DigDir = GroundNormal % SlipDir;
    SnowOffset = (start - info.Ipos) * GroundNormal;
    DownHill = getDownHill(GroundNormal, Forward);
    HitType = static_cast<eHitType>(info.HitType);
    return true;
}

// Descriptive name: makes it no rotation. An inline of the original, inferred: retail makes the zeros and the address again
// after the call, as after an inline function.
static inline tquat& identityRotation(tquat& q)
{
    q.set(1.0f, 0.0f, 0.0f, 0.0f);
    return q;
}

void cBoarder::resetOrientation()
{
    identityRotation(Rotation);
    rotateOrientation(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), -1.5707964f);
}

// Turns the rider's rotation by an angle about a unit axis. The four checks are taken to be a test for a bad number.
void cBoarder::rotateOrientation(const t4Vector& axis, float angle)
{
    float sine;
    float cosine;
    fSinCos(angle * 0.5f, &sine, &cosine);
    Rotation = multiply(tquat(cosine, sine * axis.Vector.X, sine * axis.Vector.Y, sine * axis.Vector.Z), Rotation);
    ASSERT(Rotation.W > -1e30f && Rotation.W < 1e30f);
    ASSERT(Rotation.X > -1e30f && Rotation.X < 1e30f);
    ASSERT(Rotation.Y > -1e30f && Rotation.Y < 1e30f);
    ASSERT(Rotation.Z > -1e30f && Rotation.Z < 1e30f);
    updateOrientationImplicit();
}

// Makes the axes and the heading from the rotation (SSX 3's cRider::updateOrientationImplicit).
void cBoarder::updateOrientationImplicit()
{
    Rotation.normalize();
    const tquat& rotation = Rotation;
    Side = rotation.xform(t4Vector(1.0f, 0.0f, 0.0f, 0.0f));
    Forward = rotation.xform(t4Vector(0.0f, 1.0f, 0.0f, 0.0f));
    Up = rotation.xform(t4Vector(0.0f, 0.0f, 1.0f, 0.0f));
    Heading = EA::Math::fATan2(Forward.Vector.Y, Forward.Vector.X);
}

// Works out his lean's angle, moves the board out to the side by the lean when he is fast enough, and lets
// DampGroundNormal follow the ground's normal.
void cBoarder::updateLeanOffset()
{
    LeanAngle = Lean.X * 1.0173614f;
    if (RiderAnim->CurrentAnimID == kAID_J_2GO || MotionState == MS_Railslide || ControlState == CS_LandHard ||
        ControlState == CS_Bump || ControlState == CS_Wipeout || ControlState == CS_WipeoutRecover ||
ControlState == CS_ChangeFakie || ControlState == CS_FakieCruise) {
        LeanOffset.RateSlide(0.0f, 66.666664f);
    } else {
        float speed = Speed * 0.6944444f;
        float target = Lean.X * -60.0f;
        if (speed < 1.0f) {
            target *= speed;
        }
        LeanOffset.RateSlide(target, 66.666664f);
    }
    const float part = tickPart(1.0f / 3.0f);
    DampGroundNormal = !(DampGroundNormal + GroundNormal * (port_tick_hz == 60 ? 0.5f : part / (1.0f - part)));
}

// Descriptive name: sets a matrix's position, one component at a time.
static inline void setOffset(t4Matrix& matrix, const t4Vector& offset)
{
    matrix.Rows[3].Vector.X = offset.Vector.X;
    matrix.Rows[3].Vector.Y = offset.Vector.Y;
    matrix.Rows[3].Vector.Z = offset.Vector.Z;
    matrix.Rows[3].Vector.W = offset.Vector.W;
}
// Builds the rider's matrix from his rotation and place, with the spin and flip about the model's middle, keeps the
// BoardMatrix's copy of it, poses the model and finds the BoardMatrix's four corners (descriptive reading).
void cBoarder::updateSkeleton()
{
    Rotation.matrix(RiderMatrix);
    setOffset(RiderMatrix, Position + DampGroundNormal * RideHeight +
                        DigDir * (Entry->Scale * LeanOffset.X));
    ASSERT(RiderMatrix.Rows[0].Vector.X > -1e30f && RiderMatrix.Rows[0].Vector.X < 1e30f);
    if (SpinAngle != 0.0f || FlipAngle != 0.0f) {
        const tBlendedPose* pose = &Model.Poses[0];
        const t3Vector* offset = &pose->Position;
        float up = offset->Vector.Z;
        float height = pose->Scale.Vector.X;
        height *= up;
        RiderMatrix.translate(t4Vector(0.0f, 0.0f, height, 1.0f));
        RiderMatrix.rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), SpinAngle);
        RiderMatrix.rotate(t4Vector(1.0f, 0.0f, 0.0f, 0.0f), FlipAngle);
        RiderMatrix.translate(t4Vector(0.0f, 0.0f, -height, 1.0f));
    }

    const tBlendedPose* pose = &Model.Poses[0];
    const t3Vector* offset = &pose->Position;
    t4Vector place(pose->Scale.Vector.X * *offset, 1.0f);
    BoardMatrix = RiderMatrix;
    poseBoard(BoardMatrix, GroundAmount);
    if (Entry->WalksWithoutBoard) {
        t4Vector where = RiderMatrix * place;
        RiderMatrix.rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), -WalkTurn);
        t4Vector turned = RiderMatrix * place;
        setOffset(RiderMatrix, getMatrixPosition(RiderMatrix) + where - turned);
    }

    cRiderAnim* player = RiderAnim;
    if (player) {
        if (!(ControlState == CS_Void && player->CurrentAnimID) && player->CurrentAnimID != kAID_T_EXPERIMENT &&
            player->CurrentAnimID != kAID_TW_EXPERIMENT &&
            ControlState != CS_FinishLine) {
            if (MotionState == MS_Ground || MotionState == MS_Static) {
                place += DampGroundNormal * KneeOffset * Entry->Scale;
            }
            t4Vector first;
            t4Vector second;
            RiderMatrix.translate(place);
            Model.poseBoard(&BoardMatrix);
            if (Entry->WalksWithoutBoard) {
                if (static_cast<unsigned int>(MotionState - 2) < 2) {
                    float sine;
                    float cosine;
                    fSinCos(ForwardDistance * (-0.007853982f / Entry->Scale),
                                  &sine, &cosine);
                    t4Vector base = Position - getMatrixPosition(RiderMatrix);
                    base = getMatrixPosition(RiderMatrix) + Up * (base * Up);
                    float width = Entry->Scale * 15.0f;
                    float reach = Entry->Scale * 60.0f;
                    float lift = Entry->Scale * 25.0f;
                    first = base + width * Side + reach * bracket(-0.8f, cosine, 0.8f) * Forward +
                                     lift * (sine < 0.1f ? 0.1f : sine) * Up;
                    second = base - width * Side - reach * bracket(-0.8f, cosine, 0.8f) * Forward -
                                      lift * (0.1f < sine ? 0.1f : sine) * Up;
                    Model.poseRider(&RiderMatrix, &first, &second);
                } else {
                    Model.poseBody(&RiderMatrix);
                }
                DefaultBones[4].rotate(t4Vector(1.0f, 0.0f, 0.0f, 0.0f), WalkTurn);
            } else {
                first = Model.transformHotSpot(kModelPart_Board, 1, &BoardMatrix);
                second = Model.transformHotSpot(kModelPart_Board, 0, &BoardMatrix);
                Model.poseRider(&RiderMatrix, &first, &second);
            }
        } else {
            RiderMatrix.translate(place);
            Model.poseBody(&RiderMatrix);
            Model.poseBoard(&BoardMatrix);
        }

        updateBoardCorners();
    }
}

// ONLINE: a function, as they are also needed of riders whom another machine moves.
void cBoarder::updateBoardCorners()
{
    t4Vector centre = getMatrixPosition(BoardMatrix);
    float front;
    float back;
    float side;
    if (BoardKind == kBoard_BX) {
        front = 96.09368f;
        back = 98.02858f;
        side = 16.22651f;
    } else if (BoardKind == kBoard_Freestyle) {
        front = 84.922966f;
        back = 84.07263f;
        side = 16.232784f;
    } else {
        front = 114.15547f;
        back = 124.23839f;
        side = 15.998993f;
    }
    if (Entry->Goofy) {
        float swapped = front;
        front = back;
        back = swapped;
    }
    t4Vector nose = centre + front * Entry->Scale * copyXAxis(BoardMatrix);
    t4Vector tail = centre - back * Entry->Scale * copyXAxis(BoardMatrix);
    t4Vector across = side * Entry->Scale * copyZAxis(BoardMatrix);
    BoardCorners.Rows[0] = nose + across;
    BoardCorners.Rows[1] = nose - across;
    BoardCorners.Rows[2] = tail + across;
    BoardCorners.Rows[3] = tail - across;
}

// Turns a matrix by the root joint of the board's pose (its angles and place), and on the ground leans it to the
// ground's normal and lifts it by the board's chatter.
void cBoarder::poseBoard(t4Matrix& matrix, float)
{
    t4Matrix rotation;
    setFrameMatrix(rotation, Model.Poses[kModelPart_Board].Scale.Vector.X * Model.Poses[kModelPart_Board].Position,
                   anglesOf(&Model.Poses[kModelPart_Board].Joints[0]));
    matrix *= rotation;
    float zero = 0.0f; // retail has it ready before the test of the state
    if (MotionState == MS_Ground) {
        t4Vector row = copyXAxis(matrix);
        t4Vector axis = DampGroundNormal % row;
        float length = ~axis;
        if (length > 1e-8f) {
            axis /= length;
            if (length > 0.99999f) {
                length = 0.99999f;
            }
            if (DampGroundNormal * row > zero) {
                matrix.preRotate(axis, -EA::Math::fACos(length));
            } else {
                matrix.preRotate(axis, EA::Math::fACos(length));
            }
        }
        if (ChatterMag > 0.0f) {
            t4Vector raise = t4Vector(0.0f, 0.0f, 0.0f, 1.0f) + GroundNormal * ChatterMag;
            matrix.translate(raise);
        }
    }
}

// Flies the rider for a time in one Runge-Kutta step.
void cBoarder::predictFlight(float time, t4Vector& position, t4Vector& velocity)
{
    tFlight change1;
    tFlight change2;
    tFlight change3;
    tFlight change4;
    tFlight flight(position, velocity);
    getChange(flight, change1);
    change1 = change1 * time;
    getChange(flight + change1 / 2.0f, change2);
    change2 = change2 * time;
    getChange(flight + change2 / 2.0f, change3);
    change3 = change3 * time;
    getChange(flight + change3, change4);
    change4 = change4 * time;
    flight = flight + (change1 + change4) / 6.0f + (change2 + change3) / 3.0f;
    position = flight.Place;
    velocity = flight.Velocity;
}

// Whether the rider lands on his feet; gives the angle between the board and the way he moves, and how far the board is
// pitched against the ground.
bool cBoarder::checkLanding(const t4Vector& normal, float& angle, float& lean)
{
    cRiderAnim* player = RiderAnim;
    if (isClipType(player->CurrentAnimID, kAnimCategory_Tweak) ||
        isClipType(player->CurrentAnimID, kAnimCategory_Grab)) {
        if (!player->isCurrentAnimEventSet(kClipPoint_Event3)) {
            return false;
        }
    }
    if (!isLandable(SurfaceType)) {
        return false;
    }
    if (SurfaceType == eST_Reset) {
        return false;
    }
    int control = ControlState;
    setControlState(CS_Void);
    t4Vector direction = Velocity * (1.0f / Speed);
    direction = !(direction - (direction * Up) * Up);
    angle = EA::Math::fACos(bracket(-0.9999999f, Forward * direction, 0.9999999f));
    lean = -EA::Math::fATan2(Forward * normal, Up * normal);
    float landing = lean;
    float off = EA::Math::fAbs(angle);
    if (off > 1.5707964f) {
        landing = -landing;
        off = 3.1415927f - off;
    }
    float leeway = Entry->Stats[kAbility_Landing] * -1.0374061f * 0.003921569f + 2.0408039f;
    landing *= leeway;
    if (landing <= 1.9204873f && landing >= -2.2838976f) {
        if (control != CS_Spin) {
            return true;
        }
        if (EA::Math::fAbs(off) <= leeway * 70.036057f * 0.017453292f) {
            return true;
        }
    }
    return false;
}

// Descriptive name: turns the rider about his up axis.
static inline void turnAround(cBoarder* rider, float angle)
{
    do { // retail works the axis out from the call's own copy of the rider
        rider->rotateOrientation(rider->Up, angle);
    } while (0);
}

void cBoarder::endRailslide()
{
    if (RailslideMode) {
        RiderAnim->setHeadingOffset(IsRidingFakie ? 3.1415927f : 0.0f);
        if (static_cast<unsigned int>(RiderAnim->CurrentAnimID - kAID_RSJ_BS_TOFLIPFWD) < 2) {
            RiderAnim->changeHeadingOffset(-3.1415927f);
            turnAround(this, 3.1415927f);
        }
    }
}

void cAnimPlayer::changeListHeadingOffset(float value)
{
    List.changeHeadingOffset(value);
}

} // namespace ssx::online::ssx1::ride
