// Copied from SSX (2000)'s decomp (math/matrix.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef MATH_MATRIX_H
#define MATH_MATRIX_H

#include "math/vector.h"

namespace ssx::online::ssx1::game {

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
    // Copying a matrix is inline asm in the original: wherever retail does it (after every product returned by value,
    // about 35 places) the eight instructions stay together in this order, with two temporaries, and both addresses
    // are in registers. The compiler's own copies come out in other orders. The temporaries are ints, as in copyQuad().
    t4Matrix(const t4Matrix& m)
    {
        Rows[0].Quad = m.Rows[0].Quad;
        Rows[1].Quad = m.Rows[1].Quad;
        Rows[2].Quad = m.Rows[2].Quad;
        Rows[3].Quad = m.Rows[3].Quad;
    }
    // Where retail loads the source pointer again for every row, the original
    // copied the rows one by one: write Rows[i] = m.Rows[i] in the caller there.
    t4Matrix& operator=(const t4Matrix& m)
    {
        Rows[0].Quad = m.Rows[0].Quad;
        Rows[1].Quad = m.Rows[1].Quad;
        Rows[2].Quad = m.Rows[2].Quad;
        Rows[3].Quad = m.Rows[3].Quad;
        return *this;
    }

    // The operators below run on VU0 with SSX 3's bodies; Tricky has the same instructions in line in dozens of
    // functions.

    // PORT: the VU0 bodies below as plain C++ (games/ssx/port). Row i of a product is the basis rows weighted by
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

    // The product: row i is this[0] * other[i].x + this[1] * other[i].y + this[2] * other[i].z + this[3] * other[i].w.
    // The noreorder keeps the last store out of a following branch's delay slot.
    t4Matrix operator*(const t4Matrix& other) const
    {
        t4Matrix result;
        for (int i = 0; i < 4; ++i) result.Rows[i] = ps2Combine(Rows, other.Rows[i]); // the other first, then this: not as SSX Tricky's
        return result;
    }

    // The same product in place: this matrix becomes this * other, so other acts on a vector first. SSX 3's has no
    // noreorder block, and Tricky gives no reason to add one: of its in-place products only one is followed by a jump.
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

    // SSX 3's rotations, angles in radians. With right-handed axes they turn a vector clockwise, seen with the axis
    // pointing at the viewer: the other way than tquat's rotation by the same axis and angle (tquat::rotate, then
    // tquat::matrix).
    void setRotation(const t4Vector& axis, float angle);
    void rotate(const t4Vector& axis, float angle);    // turns before this matrix acts: this * rotation
    void preRotate(const t4Vector& axis, float angle); // turns after it, about its own position: the translation stays

    // The translation, by value (SSX 3's; in line in cPS2GraphicsMan::RenderModel).
    t4Vector getOffset() const
    {
        t4Vector offset;
        offset.quad() = Rows[3].quad();
        return offset;
    }

    // The first row, by value (SSX 3's name and form).
    t4Vector getXAxis() const
    {
        t4Vector axis;
        axis.quad() = Rows[0].quad();
        return axis;
    }

    t4Vector getYAxis() const
    {
        t4Vector axis;
        axis.quad() = Rows[1].quad();
        return axis;
    }

    t4Vector getZAxis() const
    {
        t4Vector axis;
        axis.quad() = Rows[2].quad();
        return axis;
    }

    // The sum, element by element. The instructions are Tricky's own (GenerateBlendedMatrices, 0x1E7AC0, in
    // render/ps2graphicsman).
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
    void translate(const t4Vector& v)
    { Rows[3] = ps2Combine(Rows, v); }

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

    // Transposes the matrix in place with the EE's 128-bit MMI word interleaves (PSP name; the body
    // is SSX 3's, from its include/vector.h).
    void transpose()
    {
        t4Matrix t = *this;
        Rows[0].Vector.Y = t.Rows[1].Vector.X; Rows[0].Vector.Z = t.Rows[2].Vector.X; Rows[0].Vector.W = t.Rows[3].Vector.X;
        Rows[1].Vector.X = t.Rows[0].Vector.Y; Rows[1].Vector.Z = t.Rows[2].Vector.Y; Rows[1].Vector.W = t.Rows[3].Vector.Y;
        Rows[2].Vector.X = t.Rows[0].Vector.Z; Rows[2].Vector.Y = t.Rows[1].Vector.Z; Rows[2].Vector.W = t.Rows[3].Vector.Z;
        Rows[3].Vector.X = t.Rows[0].Vector.W; Rows[3].Vector.Y = t.Rows[1].Vector.W; Rows[3].Vector.Z = t.Rows[2].Vector.W;
    }

    static const t4Matrix Identity; // PSP name
};

// A vector through a matrix: m[0] * v.x + m[1] * v.y + m[2] * v.z + m[3] * v.w. SSX 3's loads the vector before the
// matrix; all of Tricky's load it after.
// As in SSX 3, the compiler only gets the matrix's address, so it isn't told that the asm reads the matrix: check a
// caller that fills a local matrix just before. An "m"(m) input would tell it, but costs cPS2GraphicsMan's
// DrawString3D functions their match.
inline t4Vector operator*(const t4Matrix& m, const t4Vector& v)
{
    return t4Vector(t4Matrix::ps2Combine(m.Rows, v));
}

// SSX 3's (from its bxshadow.cpp): each number is the dot product of v with a row, so this is m's transpose times v, where
// operator* is m times v. For a rotation that is the way back.
inline t4Vector transform(const t4Matrix& m, const t4Vector& v)
{
    t4Vector result;
    result.Vector.X = v.Vector.X * m.Rows[0].Vector.X + v.Vector.Y * m.Rows[0].Vector.Y +
        v.Vector.Z * m.Rows[0].Vector.Z + v.Vector.W * m.Rows[0].Vector.W;
    result.Vector.Y = v.Vector.X * m.Rows[1].Vector.X + v.Vector.Y * m.Rows[1].Vector.Y +
        v.Vector.Z * m.Rows[1].Vector.Z + v.Vector.W * m.Rows[1].Vector.W;
    result.Vector.Z = v.Vector.X * m.Rows[2].Vector.X + v.Vector.Y * m.Rows[2].Vector.Y +
        v.Vector.Z * m.Rows[2].Vector.Z + v.Vector.W * m.Rows[2].Vector.W;
    result.Vector.W = v.Vector.X * m.Rows[3].Vector.X + v.Vector.Y * m.Rows[3].Vector.Y +
        v.Vector.Z * m.Rows[3].Vector.Z + v.Vector.W * m.Rows[3].Vector.W;
    return result;
}

void fSinCos(float angle, float* sine, float* cosine);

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

// Descriptive name: a row of a matrix by value, its numbers read one by one.
static inline t4Vector copyRow(const t4Matrix& m, int row)
{
    const float* values = &m.Rows[row].Vector.X;
    return t4Vector(values[0], values[1], values[2], values[3]);
}

// The first three rows, copied component by component (descriptive names).
static inline t4Vector copyXAxis(const t4Matrix& m)
{
    return t4Vector(m.Rows[0].Vector.X, m.Rows[0].Vector.Y, m.Rows[0].Vector.Z, m.Rows[0].Vector.W);
}

static inline t4Vector copyYAxis(const t4Matrix& m)
{
    return t4Vector(m.Rows[1].Vector.X, m.Rows[1].Vector.Y, m.Rows[1].Vector.Z, m.Rows[1].Vector.W);
}

static inline t4Vector copyZAxis(const t4Matrix& m)
{
    return t4Vector(m.Rows[2].Vector.X, m.Rows[2].Vector.Y, m.Rows[2].Vector.Z, m.Rows[2].Vector.W);
}

// Descriptive name: a transform's position, by value. An inline of the original, inferred. In this game it builds the
// vector from the row's four floats (cBoarderSphereTree::Update loads and stores them one by one); Tricky's copies the
// row through a local.
inline t4Vector getMatrixPosition(const t4Matrix& m)
{
    return t4Vector(m.Rows[3].Vector.X, m.Rows[3].Vector.Y, m.Rows[3].Vector.Z, m.Rows[3].Vector.W);
}

// Descriptive name: a vector copied component by component.
static inline void copyParts(t4vect& to, const t4Vector& from)
{
    to.Vector.X = from.Vector.X;
    to.Vector.Y = from.Vector.Y;
    to.Vector.Z = from.Vector.Z;
    to.Vector.W = from.Vector.W;
}

inline void t4Matrix::preRotate(const t4Vector& axis, float angle)
{
    t4Matrix old(*this);
    t4Vector offset = getMatrixPosition(old);
    t4Vector origin(0.0f, 0.0f, 0.0f, 1.0f);
    copyParts(old.Rows[3], origin);
    setRotation(axis, angle);
    Rows[3].Vector.X = offset.Vector.X;
    Rows[3].Vector.Y = offset.Vector.Y;
    Rows[3].Vector.Z = offset.Vector.Z;
    Rows[3].Vector.W = offset.Vector.W;
    *this *= old;
}

// Descriptive name: the matrix of a position and three angles (radians), one axis after the other. SSX Tricky has the
// same in line.
static inline void setFrameMatrix(t4Matrix& matrix, const t3Vector& position, const t3Vector& angles)
{
    float sinX;
    float cosX;
    float sinY;
    float cosY;
    float sinZ;
    float cosZ;
    fSinCos(angles.Vector.X, &sinX, &cosX);
    fSinCos(angles.Vector.Y, &sinY, &cosY);
    fSinCos(angles.Vector.Z, &sinZ, &cosZ);
    float sinXsinY = sinX * sinY;
    float cosXsinZ = cosX * sinZ;
    matrix.Rows[0].Vector.X = cosY * cosZ;
    matrix.Rows[0].Vector.Y = -cosY * sinZ;
    matrix.Rows[0].Vector.Z = sinY;
    matrix.Rows[0].Vector.W = 0.0f;
    matrix.Rows[1].Vector.X = sinXsinY * cosZ + cosXsinZ;
    matrix.Rows[1].Vector.Y = cosX * cosZ - sinXsinY * sinZ;
    matrix.Rows[1].Vector.Z = -sinX * cosY;
    matrix.Rows[1].Vector.W = 0.0f;
    matrix.Rows[2].Vector.X = sinX * sinZ - cosX * sinY * cosZ;
    matrix.Rows[2].Vector.Y = cosXsinZ * sinY + sinX * cosZ;
    matrix.Rows[2].Vector.Z = cosX * cosY;
    matrix.Rows[2].Vector.W = 0.0f;
    matrix.Rows[3].Vector.X = position.Vector.X;
    matrix.Rows[3].Vector.Y = position.Vector.Y;
    matrix.Rows[3].Vector.Z = position.Vector.Z;
    matrix.Rows[3].Vector.W = 1.0f;
}

} // namespace ssx::online::ssx1::game

#endif /* MATH_MATRIX_H */
