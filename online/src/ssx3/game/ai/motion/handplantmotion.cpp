// Copied from SSX 3 (the decomp's src/ai/motion/handplantmotion.cpp).
#include "common.h"
#include "outside.h"
#include "ai/motion/handplantmotion.h"
#include "path/pathsys.h"
#include "ai/airpredictor.h"
#include "animation/animmodel.h"
#include "intersect/intersectinfo.h"
#include "object/spline3d.h"

namespace ssx::online::ssx3::game {

// Sets the rider's velocity to reach the spline point in the time taken to enter the handplant.
void cHandplantMotion::gainFocus(eMotionState prev)
{
    Velocity = (SplinePos - Orientation.P) / EnterSec;
}

// The inverse rotation (the PSP calls tquat::invert): a copy with x, y and z negated, which is how retail builds
// it here (descriptive name).
static inline tquat conjugate(const t4Vector& q)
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

// Starts a handplant at the intersection point: records the approach, picks toeside or heelside, and works out
// the rotation that stands the rider up across the spline, as a rate over the entry time.
void cHandplantMotion::init(float enterSec, const tIntersectInfo& info)
{
    InitPos = Orientation.P;
    ExitVel = t4Vector::Zero;
    SplineDir = info.Inorm;
    SplinePos = info.Ipos;
    tPose* head = &AnimModel->getSkelPose()[HeadSkelIndex];
    ApproachDir = !(SplinePos - head->P);
    EnterSec = enterSec;
    ElapsedSec = 0.0f;
    InitTangentSpeed = Velocity * SplineDir;
    IsRailSpline = info.Spline != 0 && (info.Spline->m_iFlags & 1);

    // Stand the rider up (PSP: tquat::setAxisAngle, then a multiply).
    tquat target;
    static_cast<t4Vector&>(target) = Orientation.Q;
    tquat rotation;
    t4Vector axis;
    axis = getUp() % t4Vector::ZAxis;
    float len = ~axis;
    if (len > 0.001f) {
        axis /= len;
        float sine;
        float cosine;
        EA::Math::fSinCos(EA::Math::fASin(ps2_min(len, 1.0f)) * 0.5f, sine, cosine); // <?: EA::Math::fMin does not match
        rotation = tQuaternion(cosine, sine * axis.x, sine * axis.y, sine * axis.z);
        target = rotation * target;
    }

    // Turn the board across the spline.
    t4Vector side = target.getXAxis();
    t4Vector flatDir = SplineDir;
    flatDir.z = 0.0f;
    t4Vector dir = !flatDir;
    IsToeside = dir * side < 0.0f;
    if (IsToeside) {
        dir *= -1.0f;
    }
    if (IsRidingFakie) {
        IsToeside = !IsToeside;
    }
    axis = side % dir;
    len = ~axis;
    if (len > 0.001f) {
        axis /= len;
        float sine;
        float cosine;
        EA::Math::fSinCos(EA::Math::fASin(ps2_min(len, 1.0f)) * 0.5f, sine, cosine); // <?: EA::Math::fMin does not match
        rotation = tQuaternion(cosine, sine * axis.x, sine * axis.y, sine * axis.z);
        target = rotation * target;
    }

    // The turn from the current orientation (PSP tquat::invert, then tquat::getAngleAxis).
    rotation = target * conjugate(Orientation.Q);
    rotation.getAngleAxis(SnapRotationRate, SnapRotationAxis);
    SnapRotationRate /= EnterSec;
}

void cHandplantMotion::loseFocus(eMotionState next)
{
    calcExitVel();
    setVelocity(ExitVel);
}

// Moves the rider onto the spline point and turns it while entering the handplant, then holds it there and runs
// the air predictor along the exit velocity so the rider can line up with the landing.
void cHandplantMotion::step()
{
    float dt = TimeWarp * TICK_DT;
    ElapsedSec += dt;
    if (ElapsedSec <= EnterSec) {
        float t = ElapsedSec / EnterSec;
        t = t * (t - 2.0f);
        Orientation.P = t * (InitPos - SplinePos) + InitPos;
        Orientation.P.w = 1.0f;
        // The PSP calls tquat::setAxisAngle; retail builds the quaternion with the w-first constructor and
        // copies it.
        float sine;
        float cosine;
        EA::Math::fSinCos(SnapRotationRate * dt * 0.5f, sine, cosine);
        tquat rotation;
        rotation = tQuaternion(cosine, sine * SnapRotationAxis.x, sine * SnapRotationAxis.y, sine * SnapRotationAxis.z);
        Orientation.Q = rotation * Orientation.Q;
    } else {
        Orientation.P = SplinePos;
        Velocity = t4Vector::Zero;
        if (ExitVel == t4Vector::Zero) {
            if (calcExitVel()) {
                AirPredictorPos = SplinePos + 5.0f * t4Vector::ZAxis;
                AirPredictorVel = ExitVel;
                AirPredictor->startLaunchIntoAir(AirPredictorPos, AirPredictorVel, kph2cps(120.0f));
                for (int i = 0; i < 8 || !AirPredictor->isSimDone(); i++) {
                    AirPredictor->updateFlightPath(TICK_DT, AirPredictorPos, AirPredictorVel);
                }
            }
        } else if (AirPredictor->isSimDone()) {
            if (AirPredictor->getLandNormal() * ExitVel > 0.0f) {
                alignRiderAxis(AirPredictor->getLandNormal(), AirPredictor->getLandVelocity(), TimeWarp * 2.0f,
                               TimeWarp * deg2rad(380.0f));
            }
        } else {
            AirPredictor->updateFlightPath(TICK_DT, AirPredictorPos, AirPredictorVel);
        }
    }
    updateOrientationImplicit();
}

void cHandplantMotion::resolve()
{
    updateBoundBox(0);
}

// Sets the velocity the rider leaves the handplant with, for the exit mode the handplant control picked.
// Returns false if the mode has no exit.
bool cHandplantMotion::calcExitVel()
{
    if (ExitVel != t4Vector::Zero) {
        return true;
    }
    if (HandplantMode == kHM_TransitionReflect) {
        t4Vector side = !(t4Vector::ZAxis % SplineDir);
        float tangentSpeed = InitTangentSpeed * 0.7f;
        float sideSpeed = kph2cps(IsRailSpline ? 15.0f : 2.0f);
        if (ApproachDir * side < 0.0f) {
            sideSpeed = -sideSpeed;
        }
        ExitVel = tangentSpeed * SplineDir - sideSpeed * side;
        ExitVel.z = kph2cps(IsRailSpline ? 10.0f : 0.0f);
        return true;
    } else if (HandplantMode == kHM_ExitBalanceThrough) {
        t4Vector side = !(SplineDir % t4Vector::ZAxis);
        if (side * ApproachDir < 0.0f) {
            side *= -1.0f;
        }
        ExitVel = kph2cps(IsRailSpline ? 15.0f : 5.0f) * side;
        ExitVel.z = kph2cps(IsRailSpline ? 5.0f : 0.0f);
        return true;
    } else if (HandplantMode == kHM_ExitBalanceReflect) {
        t4Vector side = !(SplineDir % t4Vector::ZAxis);
        if (side * ApproachDir > 0.0f) {
            side *= -1.0f;
        }
        ExitVel = kph2cps(IsRailSpline ? 15.0f : 5.0f) * side;
        ExitVel.z = kph2cps(IsRailSpline ? 5.0f : 0.0f);
        return true;
    } else if (HandplantMode == kHM_ExitBalanceCenter) {
        ExitVel = kph2cps(30.0f) * SplineDir;
        ExitVel.z += kph2cps(15.0f);
        return true;
    }
    return false;
}

} // namespace ssx::online::ssx3::game
