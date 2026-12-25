// Copied from SSX Tricky's decomp (math/matrix.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MATH_MATRIX_H
#define MATH_MATRIX_H

#include "bx/math3d.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// A 4x4 matrix of four rows, 16-byte aligned. Size 0x40. Only what decompiled code uses is declared.
struct alignas(16) t4Matrix {
    /* 0x00 */ t4vect Rows[4];

    t4Matrix() {}
    // The sixteen elements column by column (SSX 3's).
    t4Matrix(float m00, float m10, float m20, float m30, float m01, float m11, float m21, float m31, float m02,
             float m12, float m22, float m32, float m03, float m13, float m23, float m33)
    {
        Rows[0].Vector.X = m00;
        Rows[1].Vector.X = m10;
        Rows[2].Vector.X = m20;
        Rows[3].Vector.X = m30;
        Rows[0].Vector.Y = m01;
        Rows[1].Vector.Y = m11;
        Rows[2].Vector.Y = m21;
        Rows[3].Vector.Y = m31;
        Rows[0].Vector.Z = m02;
        Rows[1].Vector.Z = m12;
        Rows[2].Vector.Z = m22;
        Rows[3].Vector.Z = m32;
        Rows[0].Vector.W = m03;
        Rows[1].Vector.W = m13;
        Rows[2].Vector.W = m23;
        Rows[3].Vector.W = m33;
    }
    // These two copy the rows as quadwords. Some callers copy them one by one instead, with Rows[i] = m.Rows[i].
    t4Matrix(const t4Matrix& m)
    {
        Rows[0].Quad = m.Rows[0].Quad;
        Rows[1].Quad = m.Rows[1].Quad;
        Rows[2].Quad = m.Rows[2].Quad;
        Rows[3].Quad = m.Rows[3].Quad;
    }
    t4Matrix& operator=(const t4Matrix& m)
    {
        Rows[0].Quad = m.Rows[0].Quad;
        Rows[1].Quad = m.Rows[1].Quad;
        Rows[2].Quad = m.Rows[2].Quad;
        Rows[3].Quad = m.Rows[3].Quad;
        return *this;
    }

    // The operators below run on VU0 (SSX 3's).

    // The product: row i is other[0] * this[i].x + other[1] * this[i].y + other[2] * this[i].z + other[3] * this[i].w.
    // The noreorder keeps the last store out of a following branch's delay slot.
    // PORT: the VU0 bodies below as plain C++ (games/tricky/port). Row i of a product is the basis rows weighted by
    // the four components of the coefficients' row i, as VU0's multiply-accumulate does.
    static t4vect ps2Combine(const t4vect* basis, const t4vect& c)
    {
        t4vect r;
        r.Vector.X = basis[0].Vector.X * c.Vector.X + basis[1].Vector.X * c.Vector.Y + basis[2].Vector.X * c.Vector.Z + basis[3].Vector.X * c.Vector.W;
        r.Vector.Y = basis[0].Vector.Y * c.Vector.X + basis[1].Vector.Y * c.Vector.Y + basis[2].Vector.Y * c.Vector.Z + basis[3].Vector.Y * c.Vector.W;
        r.Vector.Z = basis[0].Vector.Z * c.Vector.X + basis[1].Vector.Z * c.Vector.Y + basis[2].Vector.Z * c.Vector.Z + basis[3].Vector.Z * c.Vector.W;
        r.Vector.W = basis[0].Vector.W * c.Vector.X + basis[1].Vector.W * c.Vector.Y + basis[2].Vector.W * c.Vector.Z + basis[3].Vector.W * c.Vector.W;
        return r;
    }

    // other's rows weighted by this one's.
    t4Matrix operator*(const t4Matrix& other) const
    {
        t4Matrix result;
        for (int i = 0; i < 4; ++i) result.Rows[i] = ps2Combine(other.Rows, Rows[i]);
        return result;
    }

    // Puts other in front, in place: this matrix becomes other * this (not this * other).
    void operator*=(const t4Matrix& other)
    {
        t4Matrix result;
        for (int i = 0; i < 4; ++i) result.Rows[i] = ps2Combine(Rows, other.Rows[i]);
        *this = result;
    }

    // Every element times scale (t4mat::operator*= in the PSP build).
    void operator*=(float scale)
    {
        for (int i = 0; i < 4; ++i) {
            Rows[i].Vector.X *= scale;
            Rows[i].Vector.Y *= scale;
            Rows[i].Vector.Z *= scale;
            Rows[i].Vector.W *= scale;
        }
    }

    // Rotations by an angle about a unit axis (SSX 3's names).
    void setRotation(const t4Vector& axis, float angle);
    void rotate(const t4Vector& axis, float angle);
    void preRotate(const t4Vector& axis, float angle); // keeps the translation

    // The translation, by value (SSX 3's name).
    t4Vector getOffset() const
    {
        t4Vector offset;
        offset.Quad = Rows[3].Quad;
        return offset;
    }

    // Replaces the translation (PSP name).
    void setOffset(const t4Vector& offset) { Rows[3].Quad = offset.Quad; }

    // The rows by value (SSX 3's names).
    t4Vector getXAxis() const
    {
        t4Vector axis;
        axis.Quad = Rows[0].Quad;
        return axis;
    }

    t4Vector getYAxis() const
    {
        t4Vector axis;
        axis.Quad = Rows[1].Quad;
        return axis;
    }

    t4Vector getZAxis() const
    {
        t4Vector axis;
        axis.Quad = Rows[2].Quad;
        return axis;
    }

    // The sum, element by element.
    t4Matrix operator+(const t4Matrix& other) const
    {
        t4Matrix result;
        for (int i = 0; i < 4; ++i) {
            result.Rows[i].Vector.X = Rows[i].Vector.X + other.Rows[i].Vector.X;
            result.Rows[i].Vector.Y = Rows[i].Vector.Y + other.Rows[i].Vector.Y;
            result.Rows[i].Vector.Z = Rows[i].Vector.Z + other.Rows[i].Vector.Z;
            result.Rows[i].Vector.W = Rows[i].Vector.W + other.Rows[i].Vector.W;
        }
        return result;
    }

    // Moves the last row to this * v (PSP name).
    void translate(const t4Vector& v) { Rows[3] = ps2Combine(Rows, v); }

    // Each row scaled by one component of s: row 0 by s.x, row 1 by s.y, row 2 by s.z, row 3 by s.w
    // (t4mat::scale(const t4vect&) const in the PSP build).
    t4Matrix scale(const t4Vector& s) const
    {
        t4Matrix result;
        const float f[4] = {s.Vector.X, s.Vector.Y, s.Vector.Z, s.Vector.W};
        for (int i = 0; i < 4; ++i) {
            result.Rows[i].Vector.X = Rows[i].Vector.X * f[i];
            result.Rows[i].Vector.Y = Rows[i].Vector.Y * f[i];
            result.Rows[i].Vector.Z = Rows[i].Vector.Z * f[i];
            result.Rows[i].Vector.W = Rows[i].Vector.W * f[i];
        }
        return result;
    }

    // Transposes the matrix in place, with the EE's 128-bit instructions (PSP name).
    void transpose()
    {
        t4Matrix t = *this;
        Rows[0].Vector.Y = t.Rows[1].Vector.X; Rows[0].Vector.Z = t.Rows[2].Vector.X; Rows[0].Vector.W = t.Rows[3].Vector.X;
        Rows[1].Vector.X = t.Rows[0].Vector.Y; Rows[1].Vector.Z = t.Rows[2].Vector.Y; Rows[1].Vector.W = t.Rows[3].Vector.Y;
        Rows[2].Vector.X = t.Rows[0].Vector.Z; Rows[2].Vector.Y = t.Rows[1].Vector.Z; Rows[2].Vector.W = t.Rows[3].Vector.Z;
        Rows[3].Vector.X = t.Rows[0].Vector.W; Rows[3].Vector.Y = t.Rows[1].Vector.W; Rows[3].Vector.Z = t.Rows[2].Vector.W;
    }

    // Inverts a matrix whose first three rows are a rotation: the rotation's transpose, and the offset through it (PSP name).
    inline void transposeInverse();

    static const t4Matrix Identity; // PSP name
};

inline t4Vector operator*(const t4Matrix& m, const t4Vector& v);
// Order matters for the match.
inline void t4Matrix::transposeInverse()
{
    float swap = Rows[0].Vector.Y;
    Rows[0].Vector.Y = Rows[1].Vector.X;
    Rows[1].Vector.X = swap;
    swap = Rows[0].Vector.Z;
    Rows[0].Vector.Z = Rows[2].Vector.X;
    Rows[2].Vector.X = swap;
    swap = Rows[1].Vector.Z;
    Rows[1].Vector.Z = Rows[2].Vector.Y;
    Rows[2].Vector.Y = swap;
    t4Vector position = -1.0f * getOffset();
    position.Vector.W = 0.0f;
    position = *this * position;
    position.Vector.W = 1.0f;
    setOffset(position);
}

// A vector through a matrix: m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w.
// The compiler isn't told that the asm reads the matrix, so check a caller that fills a local one just before.
inline t4Vector operator*(const t4Matrix& m, const t4Vector& v)
{
    return t4Vector(t4Matrix::ps2Combine(m.Rows, v));
}

// v times the matrix's columns (SSX 3's name).
inline t4Vector transform(const t4Matrix& m, const t4Vector& v)
{
    return t4Vector(v.Vector.X * m.Rows[0].Vector.X + v.Vector.Y * m.Rows[0].Vector.Y +
                        v.Vector.Z * m.Rows[0].Vector.Z + v.Vector.W * m.Rows[0].Vector.W,
                    v.Vector.X * m.Rows[1].Vector.X + v.Vector.Y * m.Rows[1].Vector.Y +
                        v.Vector.Z * m.Rows[1].Vector.Z + v.Vector.W * m.Rows[1].Vector.W,
                    v.Vector.X * m.Rows[2].Vector.X + v.Vector.Y * m.Rows[2].Vector.Y +
                        v.Vector.Z * m.Rows[2].Vector.Z + v.Vector.W * m.Rows[2].Vector.W,
                    v.Vector.X * m.Rows[3].Vector.X + v.Vector.Y * m.Rows[3].Vector.Y +
                        v.Vector.Z * m.Rows[3].Vector.Z + v.Vector.W * m.Rows[3].Vector.W);
}

inline void t4Matrix::setRotation(const t4Vector& axis, float angle)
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
    Rows[0].Vector.X = tx * axis.Vector.X + c;
    Rows[1].Vector.X = tx * axis.Vector.Y + sz;
    Rows[2].Vector.X = tx * axis.Vector.Z - sy;
    Rows[3].Vector.X = 0.0f;
    Rows[0].Vector.Y = ty * axis.Vector.X - sz;
    Rows[1].Vector.Y = ty * axis.Vector.Y + c;
    Rows[2].Vector.Y = ty * axis.Vector.Z + sx;
    Rows[3].Vector.Y = 0.0f;
    Rows[0].Vector.Z = tz * axis.Vector.X + sy;
    Rows[1].Vector.Z = tz * axis.Vector.Y - sx;
    Rows[2].Vector.Z = tz * axis.Vector.Z + c;
    Rows[3].Vector.Z = 0.0f;
    Rows[0].Vector.W = 0.0f;
    Rows[1].Vector.W = 0.0f;
    Rows[2].Vector.W = 0.0f;
    Rows[3].Vector.W = 1.0f;
}

inline void t4Matrix::rotate(const t4Vector& axis, float angle)
{
    t4Matrix rotation;
    rotation.setRotation(axis, angle);
    *this *= rotation;
}

inline void t4Matrix::preRotate(const t4Vector& axis, float angle)
{
    t4Matrix old(*this);
    t4Vector offset = old.getOffset();
    t4Vector origin(0.0f, 0.0f, 0.0f, 1.0f);
    old.Rows[3].Quad = origin.Quad;
    setRotation(axis, angle);
    Rows[3].Quad = offset.Quad;
    *this *= old;
}

// Descriptive name: a transform's position, by value.
inline t4Vector getMatrixPosition(const t4Matrix& m)
{
    t4Vector position = m.Rows[3];
    return position;
}

} // namespace ssx::online::tricky::game

#endif /* MATH_MATRIX_H */
