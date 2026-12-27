// Copied from SSX (2000)'s decomp (math/matrix3.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef MATH_MATRIX3_H
#define MATH_MATRIX3_H

#include "math/matrix.h"

namespace ssx::online::ssx1::game {

void fSinCos(float angle, float* sine, float* cosine); // the sine and cosine of an angle

// A 3x3 matrix (PSP name; the SSX 3 decomp has the same class). Size 0x24. Only what decompiled code uses is
// declared.
struct t3Matrix {
    static const t3Matrix Identity; // PSP name

    t3Matrix() {}
    // This game (SSX 2000) copies one element by element where a product starts from a copy
    // (cRollerNode::updateMOI), and in blocks where one is assigned: the copy constructor is the programmer's.
    t3Matrix(const t3Matrix& o)
    {
        M[0][0] = o.M[0][0];
        M[0][1] = o.M[0][1];
        M[0][2] = o.M[0][2];
        M[1][0] = o.M[1][0];
        M[1][1] = o.M[1][1];
        M[1][2] = o.M[1][2];
        M[2][0] = o.M[2][0];
        M[2][1] = o.M[2][1];
        M[2][2] = o.M[2][2];
    }
    // The nine elements column by column (SSX 3's constructor).
    t3Matrix(float m00, float m10, float m20, float m01, float m11, float m21, float m02, float m12, float m22)
    {
        M[0][0] = m00;
        M[1][0] = m10;
        M[2][0] = m20;
        M[0][1] = m01;
        M[1][1] = m11;
        M[2][1] = m21;
        M[0][2] = m02;
        M[1][2] = m12;
        M[2][2] = m22;
    }
    // Descriptive name: the nine elements in place, row by row (in line in tCamTarget::followRider, which does it twice).
    void setIdentity()
    {
        M[0][0] = 1.0f;
        M[0][1] = 0.0f;
        M[0][2] = 0.0f;
        M[1][0] = 0.0f;
        M[1][1] = 1.0f;
        M[1][2] = 0.0f;
        M[2][0] = 0.0f;
        M[2][1] = 0.0f;
        M[2][2] = 1.0f;
    }
    // The product: (a * b) * v = a * (b * v), as t4Matrix's. In this game it is a copy multiplied in place.
    inline t3Matrix operator*(const t3Matrix& o) const;
    // Multiplies in place: *this = *this * o (SSX 3's name and body, like the four below).
    t3Matrix& operator*=(const t3Matrix& o)
    {
        t3Matrix t(*this);
        M[0][0] = t.M[0][0] * o.M[0][0] + t.M[1][0] * o.M[0][1] + t.M[2][0] * o.M[0][2];
        M[1][0] = t.M[0][0] * o.M[1][0] + t.M[1][0] * o.M[1][1] + t.M[2][0] * o.M[1][2];
        M[2][0] = t.M[0][0] * o.M[2][0] + t.M[1][0] * o.M[2][1] + t.M[2][0] * o.M[2][2];
        M[0][1] = t.M[0][1] * o.M[0][0] + t.M[1][1] * o.M[0][1] + t.M[2][1] * o.M[0][2];
        M[1][1] = t.M[0][1] * o.M[1][0] + t.M[1][1] * o.M[1][1] + t.M[2][1] * o.M[1][2];
        M[2][1] = t.M[0][1] * o.M[2][0] + t.M[1][1] * o.M[2][1] + t.M[2][1] * o.M[2][2];
        M[0][2] = t.M[0][2] * o.M[0][0] + t.M[1][2] * o.M[0][1] + t.M[2][2] * o.M[0][2];
        M[1][2] = t.M[0][2] * o.M[1][0] + t.M[1][2] * o.M[1][1] + t.M[2][2] * o.M[1][2];
        M[2][2] = t.M[0][2] * o.M[2][0] + t.M[1][2] * o.M[2][1] + t.M[2][2] * o.M[2][2];
        return *this;
    }
    // The matrix times v (SSX 3's).
    t3Vector operator*(const t3Vector& v) const
    {
        t3Vector r;
        r.Vector.X = M[0][0] * v.Vector.X + M[1][0] * v.Vector.Y + M[2][0] * v.Vector.Z;
        r.Vector.Y = M[0][1] * v.Vector.X + M[1][1] * v.Vector.Y + M[2][1] * v.Vector.Z;
        r.Vector.Z = M[0][2] * v.Vector.X + M[1][2] * v.Vector.Y + M[2][2] * v.Vector.Z;
        return r;
    }
    // Rotation by angle radians about axis, clockwise as t4Matrix's: the other way than tquat's.
    void setRotation(const t3Vector& axis, float angle)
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
        M[0][0] = tx * axis.Vector.X + c;
        M[1][0] = tx * axis.Vector.Y + sz;
        M[2][0] = tx * axis.Vector.Z - sy;
        M[0][1] = ty * axis.Vector.X - sz;
        M[1][1] = ty * axis.Vector.Y + c;
        M[2][1] = ty * axis.Vector.Z + sx;
        M[0][2] = tz * axis.Vector.X + sy;
        M[1][2] = tz * axis.Vector.Y - sx;
        M[2][2] = tz * axis.Vector.Z + c;
    }
    void rotate(const t3Vector& axis, float angle)
    {
        t3Matrix rotation;
        rotation.setRotation(axis, angle);
        *this *= rotation;
    }
    // The matrix times the x, y and z of v; w is passed through (SSX 3's).
    t4Vector operator*(const t4Vector& v) const
    {
        t4Vector r;
        r.Vector.X = M[0][0] * v.Vector.X + M[1][0] * v.Vector.Y + M[2][0] * v.Vector.Z;
        r.Vector.Y = M[0][1] * v.Vector.X + M[1][1] * v.Vector.Y + M[2][1] * v.Vector.Z;
        r.Vector.Z = M[0][2] * v.Vector.X + M[1][2] * v.Vector.Y + M[2][2] * v.Vector.Z;
        r.Vector.W = v.Vector.W;
        return r;
    }
    // Swaps rows and columns (PSP name).
    void transpose()
    {
        float t = M[0][1];
        M[0][1] = M[1][0];
        M[1][0] = t;
        t = M[0][2];
        M[0][2] = M[2][0];
        M[2][0] = t;
        t = M[1][2];
        M[1][2] = M[2][1];
        M[2][1] = t;
    }

    t3Matrix operator*(float scale) const
    {
        t3Matrix r;
        r.M[0][0] = M[0][0] * scale;
        r.M[0][1] = M[0][1] * scale;
        r.M[0][2] = M[0][2] * scale;
        r.M[1][0] = M[1][0] * scale;
        r.M[1][1] = M[1][1] * scale;
        r.M[1][2] = M[1][2] * scale;
        r.M[2][0] = M[2][0] * scale;
        r.M[2][1] = M[2][1] * scale;
        r.M[2][2] = M[2][2] * scale;
        return r;
    }
    // PSP name.
    t3Matrix& operator*=(float scale)
    {
        M[0][0] *= scale;
        M[0][1] *= scale;
        M[0][2] *= scale;
        M[1][0] *= scale;
        M[1][1] *= scale;
        M[1][2] *= scale;
        M[2][0] *= scale;
        M[2][1] *= scale;
        M[2][2] *= scale;
        return *this;
    }
    // Replaces the matrix with its inverse: the adjugate over the determinant (SSX 3's). Returns the matrix:
    // cWorldLine::IntersectSubPatch multiplies with the result.
    t3Matrix& invert()
    {
        // The cofactors are plain floats in this game (retail keeps them in registers and stores only the scaled
        // matrix, which it then copies over this one in a block).
        float a00 = M[1][1] * M[2][2] - M[1][2] * M[2][1];
        float a01 = M[2][1] * M[0][2] - M[2][2] * M[0][1];
        float a02 = M[0][1] * M[1][2] - M[0][2] * M[1][1];
        float a10 = M[2][0] * M[1][2] - M[2][2] * M[1][0];
        float a11 = M[0][0] * M[2][2] - M[0][2] * M[2][0];
        float a12 = M[1][0] * M[0][2] - M[1][2] * M[0][0];
        float a20 = M[1][0] * M[2][1] - M[1][1] * M[2][0];
        float a21 = M[2][0] * M[0][1] - M[2][1] * M[0][0];
        float a22 = M[0][0] * M[1][1] - M[0][1] * M[1][0];
        float det = M[0][0] * a00 + M[1][0] * a01 + M[2][0] * a02;
        float inv = 1.0f / det;
        t3Matrix r(a00, a10, a20, a01, a11, a21, a02, a12, a22);
        r *= inv;
        *this = r;
        return *this;
    }

    /* 0x00 */ float M[3][3];
};

inline t3Matrix t3Matrix::operator*(const t3Matrix& o) const
{
    t3Matrix r(*this);
    r *= o;
    return r;
}

// The rotation part of a 4x4 matrix (t4Matrix::as3Matrix in the SSX 3 decomp).
static inline t3Matrix as3Matrix(const t4Matrix& m)
{
    t3Matrix r;
    r.M[0][0] = m.Rows[0].Vector.X;
    r.M[0][1] = m.Rows[0].Vector.Y;
    r.M[0][2] = m.Rows[0].Vector.Z;
    r.M[1][0] = m.Rows[1].Vector.X;
    r.M[1][1] = m.Rows[1].Vector.Y;
    r.M[1][2] = m.Rows[1].Vector.Z;
    r.M[2][0] = m.Rows[2].Vector.X;
    r.M[2][1] = m.Rows[2].Vector.Y;
    r.M[2][2] = m.Rows[2].Vector.Z;
    return r;
}

} // namespace ssx::online::ssx1::game

#endif /* MATH_MATRIX3_H */
