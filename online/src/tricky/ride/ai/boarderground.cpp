// Copied from SSX Tricky's decomp (ai/boarderground.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/motionstates.h"
#include "outside.h"
#include "ai/boardercache.h"
#include "ai/boarderhandler.h"
#include "math/quat.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "math/matrix3.h"
#include "ai/boarderground.h"
#include "ai/control/railslidecontrol.h"
#include "math/eamath.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Order matters for the match.

void cBoarder::leaveGround()
{
    setMotionState(MS_Air);
    if (ControlState == CS_Jump) {
        applyJumpPop(0.0f);
        leavePrewind();
    } else {
        LaunchAmount = Crouch.X;
        applyJumpPop(0.0f);
        setControlState(CS_NaturalAir);
    }
}

// Makes the rider jump, by how long the crouch lasted (SSX 3's cRider::applyJumpPop).
void cBoarder::applyJumpPop(float minimum)
{
    float strength = scaleAbility(Entry->Stats[kAbility_JumpPop], 0.78700274f, 0.09851468f);
    float held = LaunchAmount - Crouch.X;
    float pop = held < 0.0f ? 0.0f : held;
    float speed = ~Velocity;
    pop *= pop * strength;
    if (speed < 993.4801f) {
        pop *= speed * 0.88093346f + 24.678448f;
    } else {
        pop *= 899.86835f;
    }
    if (pop < minimum) {
        pop = minimum;
    }
    bool isPipe = false;
    if (MotionState == MS_Railslide) {
        Velocity += Up * pop;
    } else {
        float cosMin = fCos(deg2rad(50));
        float cosMax = fCos(deg2rad(70));
        float steep = (GroundNormal.Vector.Z - cosMin) * (1.0f / (cosMax - cosMin));
        // Up a steep wall, as in a pipe, the jump goes more along the wall; elsewhere away from the ground.
        if (SlipDir.Vector.Z < 0.0f || steep < 0.0f || Velocity.Vector.Z < 0.0f) {
            t4Vector normal = !(GroundNormal + SlipDir * 0.2f);
            Velocity += normal * pop;
        } else {
            t4Vector across = !t4Vector(GroundNormal.Vector.X, GroundNormal.Vector.Y, 0.0f, 0.0f);
            t4Vector slip = !(SlipDir - (SlipDir * across) * across);
            float sinMin = fSin(0.0f);
            float sinMax = fSin(deg2rad(20));
            float blend = steep * (slip.Vector.Z - sinMin) * (1.0f / (sinMax - sinMin));
            blend = bracket(0.0f, blend, 0.9f);
            isPipe = true;
            float rest = 1.0f - blend;
            t4Vector normal = !(rest * GroundNormal + blend * slip);
            Velocity = (rest * Velocity + (blend * speed) * slip) * 0.5f + normal * pop;
        }
    }
    flagEventBoostPowerUp(RiderMetrix.evTakeoff(IsRidingFakie != Entry->IsGoofy, RailslideMode, isPipe, 0));
}

// Descriptive name: the way down a slope with this normal; other where the ground is level.
t4Vector getDownHill(const t4Vector& normal, const t4Vector& other)
{
    t4Vector side = normal % t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
    float length = ~side;
    if (length > 0.0001f) {
        side /= length;
        return normal % side;
    }
    return other;
}

// Finds the surface under the board: its type, normal and height, and the axes along it. False in the air.
bool cBoarder::updateGround()
{
    tIntersectInfo info;
    t4Vector start = Position + (Entry->Scale * LeanOffset.X) * DigDir;
    t4Vector above = start + -100.0f * GroundNormal;
    t4Vector below = start + 200.0f * GroundNormal;
    cWorldLine line(above, below, 0.5f, kIntPrecision_High);
    if (terrainIntersect(&gCourseData, &line, &info, &GroundHint) < 0.0f) {
        GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
        SlipDir = !(Forward - (Forward * GroundNormal) * GroundNormal);
        DigDir = GroundNormal % SlipDir;
        DownHill = Forward;
        HitType = kHITTYPE_NONE;
        return false;
    }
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
    HitType = info.HitType;
    return true;
}

// Turns the rider to the start's direction.
void cBoarder::resetOrientation()
{
    identity(Rotation);
    rotateOrientation(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), -EA::Math::kPi / 2.0f);
}

// SSX 3's cRider::rotateOrientation: turns the rider about axis.
void cBoarder::rotateOrientation(const t4Vector& axis, float angle)
{
    float sine;
    float cosine;
    fSinCos(angle * 0.5f, &sine, &cosine);
    Rotation = multiply(tquat(cosine, sine * axis.Vector.X, sine * axis.Vector.Y, sine * axis.Vector.Z), Rotation);
    updateOrientationImplicit();
}

// SSX 3's cRider::updateOrientationImplicit: makes the axes of the rotation.
void cBoarder::updateOrientationImplicit()
{
    Rotation.normalize();
    const tquat& rotation = Rotation;
    Side = rotation.xform(t4Vector(1.0f, 0.0f, 0.0f, 0.0f));
    Forward = rotation.xform(t4Vector(0.0f, 1.0f, 0.0f, 0.0f));
    Up = rotation.xform(t4Vector(0.0f, 0.0f, 1.0f, 0.0f));
    Heading = EA::Math::fATan2(Forward.Vector.Y, Forward.Vector.X);
}

void cBoarder::updateLeanOffset()
{
    float lean = Lean.X;
    if (MotionState == MS_Railslide) {
        LeanOffset.RateSlide(0.0f, 66.666664f);
    } else {
        float speed = ~Velocity * 0.69444442f;
        float target = lean * -60.0f;
        if (speed < 1.0f) {
            target *= speed;
        }
        LeanOffset.RateSlide(target, 66.666664f);
    }
    const float part = tickPart(1.0f / 3.0f);
    DampGroundNormal = !(DampGroundNormal + GroundNormal * 0.5f);
}

// SSX 3's t4Matrix::setRotation.
static inline void setRotation(t4Matrix& matrix, const t4Vector& axis, float angle)
{
    float s;
    float c;
    fSinCos(angle, &s, &c);
    float t = 1.0f - c;
    float tx = t * axis.Vector.X;
    float ty = t * axis.Vector.Y;
    float tz = t * axis.Vector.Z;
    float sx = s * axis.Vector.X;
    float sy = s * axis.Vector.Y;
    float sz = s * axis.Vector.Z;
    matrix.Rows[0].Vector.X = tx * axis.Vector.X + c;
    matrix.Rows[1].Vector.X = tx * axis.Vector.Y + sz;
    matrix.Rows[2].Vector.X = tx * axis.Vector.Z - sy;
    matrix.Rows[3].Vector.X = 0.0f;
    matrix.Rows[0].Vector.Y = ty * axis.Vector.X - sz;
    matrix.Rows[1].Vector.Y = ty * axis.Vector.Y + c;
    matrix.Rows[2].Vector.Y = ty * axis.Vector.Z + sx;
    matrix.Rows[3].Vector.Y = 0.0f;
    matrix.Rows[0].Vector.Z = tz * axis.Vector.X + sy;
    matrix.Rows[1].Vector.Z = tz * axis.Vector.Y - sx;
    matrix.Rows[2].Vector.Z = tz * axis.Vector.Z + c;
    matrix.Rows[3].Vector.Z = 0.0f;
    matrix.Rows[0].Vector.W = 0.0f;
    matrix.Rows[1].Vector.W = 0.0f;
    matrix.Rows[2].Vector.W = 0.0f;
    matrix.Rows[3].Vector.W = 1.0f;
}

// SSX 3's t4Matrix::preRotate: turns the matrix about its own place.
static inline void preRotate(t4Matrix& matrix, const t4Vector& axis, float angle)
{
    t4Matrix old(matrix);
    t4Vector offset;
    offset = old.Rows[3];
    old.Rows[3] = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    setRotation(matrix, axis, angle);
    matrix.Rows[3] = offset;
    matrix *= old;
}

// Descriptive name.
static inline t4Matrix* getMatrices(cBoarderModelPart* bones)
{
    return bones ? bones->Matrices : 0;
}

// Descriptive name: the turn of a quaternion as a matrix.
static inline void setRotation(t4Matrix& matrix, const tquat& q)
{
    float x2 = q.X + q.X;
    float y2 = q.Y + q.Y;
    float z2 = q.Z + q.Z;
    float xx = q.X * x2;
    float yy = q.Y * y2;
    float zz = q.Z * z2;
    float xy = q.X * y2;
    float xz = q.X * z2;
    float yz = q.Y * z2;
    float wx = q.W * x2;
    float wy = q.W * y2;
    float wz = q.W * z2;
    matrix.Rows[0].Vector.X = 1.0f - yy - zz;
    matrix.Rows[1].Vector.X = xy - wz;
    matrix.Rows[2].Vector.X = xz + wy;
    matrix.Rows[3].Vector.X = 0.0f;
    matrix.Rows[0].Vector.Y = xy + wz;
    matrix.Rows[1].Vector.Y = 1.0f - xx - zz;
    matrix.Rows[2].Vector.Y = yz - wx;
    matrix.Rows[3].Vector.Y = 0.0f;
    matrix.Rows[0].Vector.Z = xz - wy;
    matrix.Rows[1].Vector.Z = yz + wx;
    matrix.Rows[2].Vector.Z = 1.0f - xx - yy;
    matrix.Rows[3].Vector.Z = 0.0f;
    matrix.Rows[0].Vector.W = 0.0f;
    matrix.Rows[1].Vector.W = 0.0f;
    matrix.Rows[2].Vector.W = 0.0f;
    matrix.Rows[3].Vector.W = 1.0f;
}

// SSX 3's t4Matrix::rotate.
static inline void rotate(t4Matrix& matrix, const t4Vector& axis, float angle)
{
    t4Matrix rotation;
    setRotation(rotation, axis, angle);
    matrix *= rotation;
}

// Descriptive name: replaces the turn of a matrix and leaves its place.
static inline void set3Matrix(t4Matrix& matrix, const t3Matrix& rotation)
{
    matrix.Rows[0].Vector.X = rotation.Matrix.M[0][0];
    matrix.Rows[0].Vector.Y = rotation.Matrix.M[0][1];
    matrix.Rows[0].Vector.Z = rotation.Matrix.M[0][2];
    matrix.Rows[1].Vector.X = rotation.Matrix.M[1][0];
    matrix.Rows[1].Vector.Y = rotation.Matrix.M[1][1];
    matrix.Rows[1].Vector.Z = rotation.Matrix.M[1][2];
    matrix.Rows[2].Vector.X = rotation.Matrix.M[2][0];
    matrix.Rows[2].Vector.Y = rotation.Matrix.M[2][1];
    matrix.Rows[2].Vector.Z = rotation.Matrix.M[2][2];
}

// Makes the rider's matrix from their rotation and place, poses the body and the board with it, and finds the four
// corners of the board (SSX 3's cRider::updateSkeleton).
void cBoarder::updateSkeleton()
{
    setRotation(RiderMatrix, Rotation);
    if (Lean.X != 0.0f && MotionState != MS_Railslide) {
        if (BoardKind == kBoard_Alpine) {
            rotate(RiderMatrix, t4Vector(0.0f, 1.0f, 0.0f, 0.0f), Lean.X * deg2rad(65));
        } else if (BoardKind == kBoard_BX) {
            rotate(RiderMatrix, t4Vector(0.0f, 1.0f, 0.0f, 0.0f), Lean.X * deg2rad(50));
        } else {
            rotate(RiderMatrix, t4Vector(0.0f, 1.0f, 0.0f, 0.0f), Lean.X * deg2rad(50));
        }
    }
    RiderMatrix.setOffset(Position + RideHeight * DampGroundNormal + Entry->Scale * LeanOffset.X * DigDir);
    // Spins and flips turn the rider about the middle of the body.
    if (SpinAngle != 0.0f || FlipAngle != 0.0f) {
        float height = Model.getSkeleton(Model.PartSkeletons[0])->getMiddle().Vector.Z;
        RiderMatrix.translate(t4Vector(0.0f, 0.0f, height, 1.0f));
        rotate(RiderMatrix, t4Vector(0.0f, 0.0f, 1.0f, 0.0f), SpinAngle);
        rotate(RiderMatrix, t4Vector(1.0f, 0.0f, 0.0f, 0.0f), FlipAngle);
        RiderMatrix.translate(t4Vector(0.0f, 0.0f, -height, 1.0f));
    }
    t4Vector center(Model.getSkeleton(Model.PartSkeletons[0])->getMiddle(), 1.0f);
    poseBoard(GroundAmount);
    if (Entry->WalksWithoutBoard) {
        t4Vector before = RiderMatrix * center;
        rotate(RiderMatrix, t4Vector(0.0f, 0.0f, 1.0f, 0.0f), -WalkTurn);
        t4Vector after = RiderMatrix * center;
        RiderMatrix.setOffset(RiderMatrix.getOffset() + before - after);
    }
    int sequence = RiderAnim.getCurrentAnimID(kSEQR_Body);
    if ((ControlState != CS_Void || sequence == kAID_G_GATESTART) && sequence != kAID_T_EXPERIMENT &&
        sequence != kAID_TW_EXPERIMENT && RiderAnim.getCurrentAnimCategory(kSEQR_Body) != kANCAT_Uber) {
        t4Vector place = center;
        if (MotionState == MS_Ground || MotionState == MS_Static) {
            place += DampGroundNormal * KneeOffset * Entry->Scale;
        }
        // Pose the body so that its feet are on the board, or on the ground for a rider who walks.
        t4Vector foot1;
        t4Vector foot0;
        if (Entry->WalksWithoutBoard) {
            if (MotionState == MS_Ground || MotionState == MS_Railslide) {
                // Both feet have made their step after 800 units: they go back and forth and up in turns.
                float sine;
                float cosine;
                fSinCos(ForwardDistance * (-EA::Math::kPi / 400.0f / Entry->Scale), &sine, &cosine);
                t4Vector base = Position - RiderMatrix.getOffset();
                base = RiderMatrix.getOffset() + base * Up * Up;
                float width = Entry->Scale * 15.0f;
                float reach = Entry->Scale * 60.0f;
                float lift = Entry->Scale * 25.0f;
                foot1 = base + width * Side + reach * bracket(-0.8f, cosine, 0.8f) * Forward +
                        lift * (sine < 0.1f ? 0.1f : sine) * Up;
                foot0 = base - width * Side - reach * bracket(-0.8f, cosine, 0.8f) * Forward -
                         lift * (0.1f < sine ? 0.1f : sine) * Up;
                RiderMatrix.translate(place - center + t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
                Model.poseBodyWithIK(&RiderMatrix, &foot1, &foot0);
            } else {
                RiderMatrix.translate(place - center + t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
                Model.poseBody(&RiderMatrix);
            }
            t4Matrix* bones = getMatrices(Model.Parts[kModelPart_Body]);
            rotate(bones[kRiderJoint_Head], t4Vector(1.0f, 0.0f, 0.0f, 0.0f), WalkTurn);
            t4Matrix* board = getMatrices(Model.Parts[kModelPart_Board]);
            board->setOffset(board->getOffset() - 15.0f * board->getYAxis() + 30.0f * board->getXAxis());
        } else {
            RiderMatrix.translate(place - center + t4Vector(0.0f, 0.0f, 0.0f, 1.0f));
            foot1 = Model.transformHotSpot(kModelPart_Board, 1, &BoardMatrix);
            foot0 = Model.transformHotSpot(kModelPart_Board, 0, &BoardMatrix);
            Model.poseBodyWithIK(&RiderMatrix, &foot1, &foot0);
            t4Matrix* bones = getMatrices(Model.Parts[kModelPart_Body]);
            t4Matrix* board = getMatrices(Model.Parts[kModelPart_Board]);
            set3Matrix(bones[kRiderJoint_Foot0], as3Matrix(*board) * FootRotation0);
            set3Matrix(bones[kRiderJoint_Foot1], as3Matrix(*board) * FootRotation1);
        }
    } else {
        Model.poseBody(&RiderMatrix);
    }
    // The corners, by how far the board of each kind reaches from its middle.
    RiderMatrix.translate(center);
    updateBoardCorners();
}

// ONLINE: a function, as they are also needed of riders whom another machine moves.
void cBoarder::updateBoardCorners()
{
    const t4Matrix& board = BoardMatrix;
    t4Vector middle = BoardMatrix.getOffset();
    float front;
    float back;
    float half;
    if (BoardKind == kBoard_BX) {
        front = 96.0936813f;
        back = 98.0285797f;
        half = 16.2265091f;
    } else if (BoardKind == kBoard_Freestyle) {
        front = 84.922966f;
        back = 84.0726318f;
        half = 16.2327843f;
    } else {
        front = 114.155472f;
        back = 124.238388f;
        half = 15.9989929f;
    }
    if (Entry->IsGoofy) {
        float swap = front;
        front = back;
        back = swap;
    }
    t4Vector tip = middle + front * Entry->Scale * BoardMatrix.getXAxis();
    t4Vector tail = middle - back * Entry->Scale * BoardMatrix.getXAxis();
    t4Vector side = half * Entry->Scale * board.getZAxis();
    BoardCorners.Rows[0] = tip + side;
    BoardCorners.Rows[1] = tip - side;
    BoardCorners.Rows[2] = tail + side;
    BoardCorners.Rows[3] = tail - side;
}

// Places the board under the rider and turns it to the ground (part of SSX 3's cRider::updateSkeleton).
// Partial: see doc/problematic_functions.md.
void cBoarder::poseBoard(float)
{
    Model.poseBoard(&RiderMatrix);
    t4Matrix* board = getMatrices(Model.Parts[kModelPart_Board]);
    if (MotionState == MS_Ground) {
        t4Vector side;
        side = board->Rows[0];
        t4Vector axis = DampGroundNormal % side;
        float sine = ~axis;
        if (sine > 1e-8f) {
            axis /= sine;
            if (sine > 0.99999f) {
                sine = 0.99999f;
            }
            if (DampGroundNormal * side > 0.0f) {
                preRotate(*board, axis, -EA::Math::fACos(sine));
            } else {
                preRotate(*board, axis, EA::Math::fACos(sine));
            }
        }
        if (ChatterMag > 0.0f) {
            board->translate(t4Vector(0.0f, 0.0f, 0.0f, 1.0f) + GroundNormal * ChatterMag);
        }
    }
    BoardMatrix = *board;
}

// Flies the rider for a time (Runge-Kutta, in steps of 0.2 s if fine). Not fine, each round takes the whole time as
// its step, but the time still goes down by 0.2 s.
void cBoarder::predictFlight(float time, t4Vector& position, t4Vector& velocity, int fine)
{
    TerminalVelocity = 3347.22217f;
    float step = time;
    while (time > 0.0f) {
        if (fine) {
            step = time > 0.2f ? 0.2f : time;
        }
        tFlight change1;
        tFlight change2;
        tFlight change3;
        tFlight change4;
        tFlight flight(position, velocity);
        getFlightChange(flight, change1);
        change1 = change1 * step;
        getFlightChange(flight + change1 / 2.0f, change2);
        change2 = change2 * step;
        getFlightChange(flight + change2 / 2.0f, change3);
        change3 = change3 * step;
        getFlightChange(flight + change3, change4);
        change4 = change4 * step;
        flight = flight + (change1 + change4) / 6.0f + (change2 + change3) / 3.0f;
        position = flight.Place;
        velocity = flight.Velocity;
        float speed = ~velocity;
        if (speed > TerminalVelocity && !port_rule_speed(this)) { // PORT: Uncapped speed
            velocity *= TerminalVelocity / speed;
        }
        time -= 0.2f;
    }
}

// Whether the rider lands on their feet; gives how far the board is off the snow's direction and off its way up.
bool cBoarder::checkLanding(const t4Vector& normal, float& angle, float& turn)
{
    if (RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab ||
        RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak ||
        RiderAnim.getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber) {
        if (!RiderAnim.isCurrentAnimEventSet(4, kSEQR_Body)) {
            return false;
        }
    }
    if (!isLandableSurface(SurfaceType)) {
        return false;
    }
    if (SurfaceType == eST_Reset) {
        return false;
    }
    setControlState(CS_Void);
    SlipDir = !(Forward - (Forward * normal) * normal);
    DigDir = normal % SlipDir;
    t4Vector direction = !Velocity;
    direction = !(direction - (direction * Up) * Up);
    angle = EA::Math::fACos(bracket(-0.9999999f, Forward * direction, 0.9999999f));
    turn = -EA::Math::fATan2(Forward * normal, Up * normal);
    // How far the board points into the ground or out of it, less for a rider who lands well.
    float landing = turn;
    if (EA::Math::fAbs(angle) > EA::Math::kPi / 2.0f) {
        landing = -landing;
    }
    landing *= scaleAbility(Entry->Stats[kAbility_Landing], -1.0374061f, 2.0408039f);
    if (landing <= 2.6840878f && landing >= -2.9678249f) {
        return true;
    }
    return false;
}

void cBoarder::endRailslide()
{
    if (ControlState == CS_Railslide) {
        setControlState(CS_Void);
    }
    onRailslideChange(this);
    if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
        if (BoardKind == kBoard_Alpine && Entry->IsGoofy != 0) {
            RiderAnim.setHeadingOffset(EA::Math::kPi);
        } else {
            RiderAnim.setHeadingOffset(0.0f);
        }
    }
}

// The compiler writes the last three: t4Vector's constructor, its scaling and t3Vector's.

} // namespace ssx::online::tricky::ride
