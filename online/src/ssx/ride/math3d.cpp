// Pieces of SSX (2000)'s decomp that have no file of their own here (bx/math3d.cpp, ai/boarder.cpp, ai/boarderrender.cpp).
#include "riding.h"
#include "math/quat.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {
tquat& tquat::set(float w, float x, float y, float z)
{
    W = w;
    X = x;
    Y = y;
    Z = z;
    return *this;
}

// The same turn applied on the left.
void tquat::prerotateto(const t4Vector& from, const t4Vector& to)
{
    t4Vector axis = from % to;
    float len = ~axis;
    if (len != 0.0f) {
        float limit = 0.99999f;
        axis /= len;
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

// Spherical interpolation from one quaternion (t = 0) to another (t = 1) along the shorter arc; nearly parallel ones
// fall back to a linear blend. SSX 3's tquat::slerp.
tquat slerp(const tquat& from, const tquat& to, float t)
{
    ASSERT(t >= 0.0f && t <= 1.0f);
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
        scaleFrom = fSin((1.0f - t) * angle) / sine;
        scaleTo = fSin(t * angle) / sine;
    } else {
        scaleFrom = 1.0f - t;
        scaleTo = t;
    }
    tquat result;
    result.X = scaleFrom * from.X + scaleTo * target.X;
    result.Y = scaleFrom * from.Y + scaleTo * target.Y;
    result.Z = scaleFrom * from.Z + scaleTo * target.Z;
    result.W = scaleFrom * from.W + scaleTo * target.W;
    return result;
}

t3vect t3vect::operator/(float scale) const
{
    t3vect result;
    result.Vector.X = Vector.X / scale;
    result.Vector.Y = Vector.Y / scale;
    result.Vector.Z = Vector.Z / scale;
    return result;
}

float t3vect::operator*(const t3vect& v) const
{
    return Vector.X * v.Vector.X + Vector.Y * v.Vector.Y + Vector.Z * v.Vector.Z;
}
} // namespace ssx::online::ssx1::game
