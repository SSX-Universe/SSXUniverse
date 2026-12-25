// Copied from SSX Tricky's decomp (bx/math3d.cpp): changed only to run in SSX Online (// ONLINE:); the poses, the sine and cosine, and what the riding turns by.
#include "common.h"
#include "bx/math3d.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "math/matrix3.h"
#include "math/quat.h"

namespace ssx::online::tricky::game {
// The rotation as a matrix, moved to the position.
t4Matrix tPose::toMatrix() const
{
    t4Matrix m;
    // x2, y2 and z2 are twice the component; xx is x * x2, and so on.
    float x2 = Q.X + Q.X;
    float y2 = Q.Y + Q.Y;
    float z2 = Q.Z + Q.Z;
    float xx = Q.X * x2;
    float xy = Q.X * y2;
    float xz = Q.X * z2;
    float yy = Q.Y * y2;
    float yz = Q.Y * z2;
    float zz = Q.Z * z2;
    float wx = Q.W * x2;
    float wy = Q.W * y2;
    float wz = Q.W * z2;
    m.Rows[0].Vector.X = 1.0f - yy - zz;
    m.Rows[1].Vector.X = xy - wz;
    m.Rows[2].Vector.X = xz + wy;
    m.Rows[3].Vector.X = P.Vector.X;
    m.Rows[0].Vector.Y = xy + wz;
    m.Rows[1].Vector.Y = 1.0f - xx - zz;
    m.Rows[2].Vector.Y = yz - wx;
    m.Rows[3].Vector.Y = P.Vector.Y;
    m.Rows[0].Vector.Z = xz - wy;
    m.Rows[1].Vector.Z = yz + wx;
    m.Rows[2].Vector.Z = 1.0f - xx - yy;
    m.Rows[3].Vector.Z = P.Vector.Z;
    m.Rows[0].Vector.W = 0.0f;
    m.Rows[1].Vector.W = 0.0f;
    m.Rows[2].Vector.W = 0.0f;
    m.Rows[3].Vector.W = 1.0f;
    return m;
}

// The rotation as a quaternion: from the trace when positive, otherwise from the largest diagonal term.
tPose::tPose(const t4Matrix& m)
{
    P = t4Vector(m.Rows[3].Vector.X, m.Rows[3].Vector.Y, m.Rows[3].Vector.Z, m.Rows[3].Vector.W);
    float trace = m.Rows[0].Vector.X + m.Rows[1].Vector.Y + m.Rows[2].Vector.Z;
    if (0.0f < trace) {
        float scale = EA::Math::fSqrt(trace + 1.0f);
        Q.W = scale * 0.5f;
        scale = 0.5f / scale;
        Q.X = (m.Rows[1].Vector.Z - m.Rows[2].Vector.Y) * scale;
        Q.Y = (m.Rows[2].Vector.X - m.Rows[0].Vector.Z) * scale;
        Q.Z = (m.Rows[0].Vector.Y - m.Rows[1].Vector.X) * scale;
    } else {
        // i is the axis with the largest term, j and k are the two after it.
        float quat[4];
        int i = 0;
        if (m.Rows[0].Vector.X < m.Rows[1].Vector.Y) {
            i = 1;
        }
        if (m.Rows[i].Array.M[i] < m.Rows[2].Vector.Z) {
            i = 2;
        }
        int j = (i + 1) % 3;
        int k = (j + 1) % 3;
        float scale = EA::Math::fSqrt(m.Rows[i].Array.M[i] - m.Rows[j].Array.M[j] - m.Rows[k].Array.M[k] + 1.0f);
        quat[i] = scale * 0.5f;
        if (scale != 0.0f) {
            scale = 0.5f / scale;
        }
        quat[3] = (m.Rows[j].Array.M[k] - m.Rows[k].Array.M[j]) * scale;
        quat[j] = (m.Rows[i].Array.M[j] + m.Rows[j].Array.M[i]) * scale;
        quat[k] = (m.Rows[i].Array.M[k] + m.Rows[k].Array.M[i]) * scale;
        Q.X = quat[0];
        Q.Y = quat[1];
        Q.Z = quat[2];
        Q.W = quat[3];
    }
}

// Reduces to the nearest quarter turn, then uses a Taylor polynomial: the cosine's
// for odd quadrants, the sine's for even ones.
float fSin(float angle)
{
    float turns = angle * (2.0f / EA::Math::kPi);
    if (angle < 0.0f) {
        turns -= 0.5f;
    } else {
        turns += 0.5f;
    }
    int quadrant = EA::Math::truncate(turns);
    angle -= turns * (EA::Math::kPi / 2.0f);
    float angleSq = angle * angle;
    float result;
    if (quadrant & 1) {
        result = angleSq * (1.0f / 40320.0f);
        result = (result + -1.0f / 720.0f) * angleSq;
        result = (result + 1.0f / 24.0f) * angleSq;
        result = (result + -0.5f) * angleSq;
        result += 1.0f;
    } else {
        result = angleSq * (1.0f / 362880.0f);
        result = (result + -1.0f / 5040.0f) * angleSq;
        result = (result + 1.0f / 120.0f) * angleSq;
        result = (result + -1.0f / 6.0f) * angleSq;
        result = result * angle + angle;
    }
    if (quadrant & 2) {
        result = -result;
    }
    return result;
}

// fSin's reduction, one quadrant on.
float fCos(float angle)
{
    float turns = angle * (2.0f / EA::Math::kPi);
    if (angle < 0.0f) {
        turns -= 0.5f;
    } else {
        turns += 0.5f;
    }
    int quadrant = EA::Math::truncate(turns);
    angle -= turns * (EA::Math::kPi / 2.0f);
    float angleSq = angle * angle;
    float result;
    if (quadrant & 1) {
        result = angleSq * (1.0f / 362880.0f);
        result = (result + -1.0f / 5040.0f) * angleSq;
        result = (result + 1.0f / 120.0f) * angleSq;
        result = (result + -1.0f / 6.0f) * angleSq;
        result = result * angle + angle;
    } else {
        result = angleSq * (1.0f / 40320.0f);
        result = (result + -1.0f / 720.0f) * angleSq;
        result = (result + 1.0f / 24.0f) * angleSq;
        result = (result + -0.5f) * angleSq;
        result += 1.0f;
    }
    if ((quadrant + 1) & 2) {
        result = -result;
    }
    return result;
}

// The same turn applied on the left.
void tquat::prerotateto(const t4Vector& from, const t4Vector& to)
{
    t4Vector axis = from % to;
    float len = ~axis;
    if (len != 0.0f) {
        float limit = 0.99999f;
        axis /= len;
        // Rounding may have made it longer than 1, which has no arc sine.
        if (limit < len) {
            len = limit;
        }
        float angle;
        if (from * to < 0.0f) {
            angle = EA::Math::kPi - EA::Math::fASin(len);
        } else {
            angle = EA::Math::fASin(len);
        }
        prerotate(axis, angle);
    }
}

// Spherical interpolation from one quaternion (amount = 0) to another (amount = 1) along the shorter arc; nearly parallel ones
// fall back to a linear blend.
tquat slerp(const tquat& from, const tquat& to, float amount)
{
    float dot = from.X * to.X + from.Y * to.Y + from.Z * to.Z
        + from.W * to.W;
    tquat target;
    if (dot < 0.0f) {
        target.X = -to.X;
        target.Y = -to.Y;
        target.Z = -to.Z;
        target.W = -to.W;
        dot = -dot;
    } else {
        target.X = to.X;
        target.Y = to.Y;
        target.Z = to.Z;
        target.W = to.W;
    }
    float scaleFrom;
    float scaleTo;
    if (1.0f - dot > 0.001f) {
        float angle = EA::Math::kPi / 2.0f - EA::Math::fASin(dot);
        float sine = fSin(angle);
        scaleFrom = fSin((1.0f - amount) * angle) / sine;
        scaleTo = fSin(amount * angle) / sine;
    } else {
        scaleFrom = 1.0f - amount;
        scaleTo = amount;
    }
    tquat result;
    result.X = scaleFrom * from.X + scaleTo * target.X;
    result.Y = scaleFrom * from.Y + scaleTo * target.Y;
    result.Z = scaleFrom * from.Z + scaleTo * target.Z;
    result.W = scaleFrom * from.W + scaleTo * target.W;
    return result;
}

} // namespace ssx::online::tricky::game
