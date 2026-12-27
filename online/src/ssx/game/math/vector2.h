// Copied from SSX (2000)'s decomp (math/vector2.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef MATH_VECTOR2_H
#define MATH_VECTOR2_H

#include "common.h"

namespace ssx::online::ssx1::game {

// EA's two-float vector (SSX 3's t2Vector; the PSP names). Only what decompiled code uses is declared.
struct t2Vector {
    t2Vector() {}
    t2Vector(float ix, float iy)
    {
        Vector.X = ix;
        Vector.Y = iy;
    }
    // SSX 3's operators.
    t2Vector operator+(const t2Vector& v) const { return t2Vector(Vector.X + v.Vector.X, Vector.Y + v.Vector.Y); }
    t2Vector operator-(const t2Vector& v) const { return t2Vector(Vector.X - v.Vector.X, Vector.Y - v.Vector.Y); }
    t2Vector operator-() const { return t2Vector(-Vector.X, -Vector.Y); }
    t2Vector operator*(float scale) const { return t2Vector(Vector.X * scale, Vector.Y * scale); }
    // This game copies one float by float (cUVScrollNode's draw functions).
    t2Vector& operator=(const t2Vector& v)
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        return *this;
    }
    // Descriptive: in line in this game's cUVScrollNode::update.
    t2Vector operator/(float scale) const { return t2Vector(Vector.X / scale, Vector.Y / scale); }
    t2Vector& operator+=(const t2Vector& v)
    {
        Vector.X += v.Vector.X;
        Vector.Y += v.Vector.Y;
        return *this;
    }

    float& x() { return Vector.X; }
    float& y() { return Vector.Y; }
    // As t4Vector's in vector.h.
    float& operator[](int index) { return (&Vector.X)[index]; }

    struct {
        float X;
        float Y;
    } Vector;
};

} // namespace ssx::online::ssx1::game

#endif /* MATH_VECTOR2_H */
