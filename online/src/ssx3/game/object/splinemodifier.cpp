// Copied from SSX 3 (the decomp's src/object/splinemodifier.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/splinemodifier.h"
#include "object/movenode.h"
#include "outside.h"
#include "util/objectinterface.h"
#include "object/instancenode.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "bx/bxutil.h"

namespace ssx::online::ssx3::game {

cSplineModifier::cSplineModifier(const tAddSplineData& data)
{
    Spline.SplineId.m_ID = 0xFFFFFFFF;
    Spline.Seg = 0;
    Spline.SegNum = 0;
    Spline.Length = 0.0f;
    State.Radius = 0.0f;
    State.SequenceType = data.Sequence;
    State.OrientType = data.Orient;
    State.HeadTweak = deg2rad(data.Heading);
    State.Force = data.Force * 100.0f;
    State.ForceTime = data.ForceTime;
    Spline.init(data.SplineId);
    setSpeed(data.Speed);
    if (data.Speed >= 0.0f) {
        State.OffsetDistance = 0.0f;
    } else {
        State.OffsetDistance = Spline.getLength();
    }
    State.Start = data.Start != 0;
    State.Complete = false;
    if (data.StartDistance != 0.0f) {
        State.OffsetDistance = data.StartDistance;
    }
    State.OffsetDistance += worldFrand(-1.0f, 1.0f) * data.RandomDistance;
    if (State.OffsetDistance < 0.0f || State.OffsetDistance > Spline.getLength()) {
        State.OffsetDistance = 0.0f;
    }
    Dir = t4Vector::Zero;
    DDir = t4Vector::Zero;
    State.RootTransformDirty = true;
    X2 = 0.0f;
    Y2 = 0.0f;
}

// The speed is given in km/h and kept in cm/s.
void cSplineModifier::setSpeed(float speed)
{
    State.Velocity = speed * (1000.0f / 36.0f);
}

// Moves along the spline. What happens at either end depends on the sequence type: 0 stops there, 2 bounces,
// 4 stops, and any other type wraps round (at the start, 4 stops at 0 like 0).
void cSplineModifier::update()
{
    if (State.ForceTime > 0.0f) {
        State.ForceTime -= cObjectInterface::getUpdateTime();
        State.Velocity += State.Force * cObjectInterface::getUpdateTime();
    }
    if (State.Start && !State.Complete) {
        State.OffsetDistance += State.Velocity * cObjectInterface::getUpdateTime();
        if (State.OffsetDistance < 0.0f) {
            if (State.SequenceType == 0) {
                State.OffsetDistance = 0.0f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else if (State.SequenceType == 2) {
                State.Velocity = -State.Velocity;
                State.OffsetDistance = -State.OffsetDistance;
            } else if (State.SequenceType == 4) {
                State.OffsetDistance = 0.0f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else {
                State.OffsetDistance += Spline.Length;
            }
        } else if (State.OffsetDistance >= Spline.Length) {
            if (State.SequenceType == 0) {
                State.OffsetDistance = Spline.Length - 0.1f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else if (State.SequenceType == 2) {
                State.Velocity = -State.Velocity;
                State.OffsetDistance = State.OffsetDistance - (State.OffsetDistance - (Spline.Length - 0.1f));
            } else if (State.SequenceType == 4) {
                State.OffsetDistance = Spline.Length - 0.1f;
                State.Velocity = -State.Velocity;
                State.Complete = true;
                State.Start = false;
            } else {
                State.OffsetDistance -= Spline.Length;
            }
        }
        State.RootTransformDirty = true;
    }
}

// Places the instance at its distance along the spline. Orient type 2 or 3 turns it to face along the spline
// (yaw) and 1 or 3 tilts it to the spline's slope (pitch); HeadTweak then turns it about the up axis.
void cSplineModifier::updateRootTransform()
{
    float roll = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    Spline.getPos(State.OffsetDistance, Pos, Dir, DDir);
    X2 = Dir.x * Dir.x;
    Y2 = Dir.y * Dir.y;
    t4Vector dir = !Dir;
    if (State.OrientType == 2 || State.OrientType == 3) {
        yaw = pitch - EA::Math::fATan2(dir.y, dir.x);
    }
    if (State.OrientType == 1 || State.OrientType == 3) {
        pitch += EA::Math::fATan2(Dir.z, EA::Math::fSqrt(X2 + Y2));
    }
    t3Vector rot(roll, pitch, yaw);
    t3Vector pos;
    pos = Pos;
    Transform.makeAnimMat(pos, rot);
    cSplineModifierState& state = State;
    if (state.HeadTweak != 0.0f) {
        t4Matrix tweak;
        tweak.setRotation(t4Vector::ZAxis, state.HeadTweak);
        Transform = tweak * Transform;
    }
    State.RootTransformDirty = false;
}

// 99.08%: one vector copy pair in the other order (see docs/problematic_functions.md).
// Adds the motion of the spline at the hit point to the hit's velocity and spin.
void cSplineModifier::updateIntersectInfo(tIntersectInfo& info)
{
    cSplineModifierState& state = State;
    if (state.Start && !state.Complete) {
        float pitch, yaw;
        yaw = pitch = 0.0f;
        if (EA::Math::fAbs(Dir.x) > 0.00001f) {
            yaw = -X2 / (X2 + Y2);
            yaw *= DDir.y / Dir.x - Dir.y * DDir.x / X2;
            pitch = 1.0f / EA::Math::fSqrt(X2 + Y2) * (DDir.z - Dir.z * (DDir.x + DDir.y) / (X2 + Y2));
        }
        t4Vector velocity = !Dir * state.Velocity;
        t4Vector angVel;
        angVel.x = 0.0f;
        angVel.z = yaw * State.Velocity;
        angVel.y = pitch * State.Velocity;
        angVel.w = 0.0f;
        angVel = Transform * angVel;
        t4Vector offset = info.Ipos - Pos;
        info.Ivel += velocity + offset % angVel;
        info.Iangvel += angVel;
    }
}

// Signal 400 sets the speed, 401 restarts the spline, 402 reverses the direction; each one restarts it.
void cSplineModifier::signal(int signal, float value)
{
    if (signal == 400) {
        setSpeed(value);
        State.Complete = false;
        State.Start = true;
    } else if (signal == 401) {
        State.Complete = false;
        State.Start = true;
    } else if (signal == 402) {
        State.Velocity = -State.Velocity;
        State.Complete = false;
        State.Start = true;
    }
}

// Saves NumModels to FocusCount, the spline, the instance and each copy's instance ID.

} // namespace ssx::online::ssx3::game
