// Copied from SSX Tricky's decomp (math/vector2.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MATH_VECTOR2_H
#define MATH_VECTOR2_H

namespace ssx::online::tricky::game {
// EA's two-float vector (SSX 3's name). Only what decompiled code uses is declared.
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
    t2Vector& operator+=(const t2Vector& v)
    {
        Vector.X += v.Vector.X;
        Vector.Y += v.Vector.Y;
        return *this;
    }

    float& x() { return Vector.X; }
    float& y() { return Vector.Y; }
    // As t4Vector's in vector.h.
    float& operator[](int index) { return Array.M[index]; }

    union {
        /* 0x0 */ struct {
            float X;
            float Y;
        } Vector;
        /* 0x0 */ struct {
            float M[2];
        } Array;
    };
};

} // namespace ssx::online::tricky::game

#endif /* MATH_VECTOR2_H */
