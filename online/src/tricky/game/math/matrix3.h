// Copied from SSX Tricky's decomp (math/matrix3.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MATH_MATRIX3_H
#define MATH_MATRIX3_H

#include "math/matrix.h"

namespace ssx::online::tricky::game {
// A 3x3 matrix (PSP name). Size 0x24.
struct t3Matrix {
    static const t3Matrix Identity; // PSP name

    t3Matrix() {}
    // The nine elements column by column.
    t3Matrix(float m00, float m10, float m20, float m01, float m11, float m21, float m02, float m12, float m22)
    {
        Matrix.M[0][0] = m00;
        Matrix.M[1][0] = m10;
        Matrix.M[2][0] = m20;
        Matrix.M[0][1] = m01;
        Matrix.M[1][1] = m11;
        Matrix.M[2][1] = m21;
        Matrix.M[0][2] = m02;
        Matrix.M[1][2] = m12;
        Matrix.M[2][2] = m22;
    }
    // The product in the order (a * b) * v = b * (a * v).
    t3Matrix operator*(const t3Matrix& o) const
    {
        t3Matrix r;
        r.Matrix.M[0][0] = Matrix.M[0][0] * o.Matrix.M[0][0] + Matrix.M[1][0] * o.Matrix.M[0][1]
                           + Matrix.M[2][0] * o.Matrix.M[0][2];
        r.Matrix.M[1][0] = Matrix.M[0][0] * o.Matrix.M[1][0] + Matrix.M[1][0] * o.Matrix.M[1][1]
                           + Matrix.M[2][0] * o.Matrix.M[1][2];
        r.Matrix.M[2][0] = Matrix.M[0][0] * o.Matrix.M[2][0] + Matrix.M[1][0] * o.Matrix.M[2][1]
                           + Matrix.M[2][0] * o.Matrix.M[2][2];
        r.Matrix.M[0][1] = Matrix.M[0][1] * o.Matrix.M[0][0] + Matrix.M[1][1] * o.Matrix.M[0][1]
                           + Matrix.M[2][1] * o.Matrix.M[0][2];
        r.Matrix.M[1][1] = Matrix.M[0][1] * o.Matrix.M[1][0] + Matrix.M[1][1] * o.Matrix.M[1][1]
                           + Matrix.M[2][1] * o.Matrix.M[1][2];
        r.Matrix.M[2][1] = Matrix.M[0][1] * o.Matrix.M[2][0] + Matrix.M[1][1] * o.Matrix.M[2][1]
                           + Matrix.M[2][1] * o.Matrix.M[2][2];
        r.Matrix.M[0][2] = Matrix.M[0][2] * o.Matrix.M[0][0] + Matrix.M[1][2] * o.Matrix.M[0][1]
                           + Matrix.M[2][2] * o.Matrix.M[0][2];
        r.Matrix.M[1][2] = Matrix.M[0][2] * o.Matrix.M[1][0] + Matrix.M[1][2] * o.Matrix.M[1][1]
                           + Matrix.M[2][2] * o.Matrix.M[1][2];
        r.Matrix.M[2][2] = Matrix.M[0][2] * o.Matrix.M[2][0] + Matrix.M[1][2] * o.Matrix.M[2][1]
                           + Matrix.M[2][2] * o.Matrix.M[2][2];
        return r;
    }
    // Multiplies in place: *this = *this * o.
    t3Matrix& operator*=(const t3Matrix& o)
    {
        t3Matrix t = *this;
        Matrix.M[0][0] = t.Matrix.M[0][0] * o.Matrix.M[0][0] + t.Matrix.M[1][0] * o.Matrix.M[0][1]
                         + t.Matrix.M[2][0] * o.Matrix.M[0][2];
        Matrix.M[1][0] = t.Matrix.M[0][0] * o.Matrix.M[1][0] + t.Matrix.M[1][0] * o.Matrix.M[1][1]
                         + t.Matrix.M[2][0] * o.Matrix.M[1][2];
        Matrix.M[2][0] = t.Matrix.M[0][0] * o.Matrix.M[2][0] + t.Matrix.M[1][0] * o.Matrix.M[2][1]
                         + t.Matrix.M[2][0] * o.Matrix.M[2][2];
        Matrix.M[0][1] = t.Matrix.M[0][1] * o.Matrix.M[0][0] + t.Matrix.M[1][1] * o.Matrix.M[0][1]
                         + t.Matrix.M[2][1] * o.Matrix.M[0][2];
        Matrix.M[1][1] = t.Matrix.M[0][1] * o.Matrix.M[1][0] + t.Matrix.M[1][1] * o.Matrix.M[1][1]
                         + t.Matrix.M[2][1] * o.Matrix.M[1][2];
        Matrix.M[2][1] = t.Matrix.M[0][1] * o.Matrix.M[2][0] + t.Matrix.M[1][1] * o.Matrix.M[2][1]
                         + t.Matrix.M[2][1] * o.Matrix.M[2][2];
        Matrix.M[0][2] = t.Matrix.M[0][2] * o.Matrix.M[0][0] + t.Matrix.M[1][2] * o.Matrix.M[0][1]
                         + t.Matrix.M[2][2] * o.Matrix.M[0][2];
        Matrix.M[1][2] = t.Matrix.M[0][2] * o.Matrix.M[1][0] + t.Matrix.M[1][2] * o.Matrix.M[1][1]
                         + t.Matrix.M[2][2] * o.Matrix.M[1][2];
        Matrix.M[2][2] = t.Matrix.M[0][2] * o.Matrix.M[2][0] + t.Matrix.M[1][2] * o.Matrix.M[2][1]
                         + t.Matrix.M[2][2] * o.Matrix.M[2][2];
        return *this;
    }
    // The matrix times v.
    t3Vector operator*(const t3Vector& v) const
    {
        t3Vector r;
        r.Vector.X = Matrix.M[0][0] * v.Vector.X + Matrix.M[1][0] * v.Vector.Y + Matrix.M[2][0] * v.Vector.Z;
        r.Vector.Y = Matrix.M[0][1] * v.Vector.X + Matrix.M[1][1] * v.Vector.Y + Matrix.M[2][1] * v.Vector.Z;
        r.Vector.Z = Matrix.M[0][2] * v.Vector.X + Matrix.M[1][2] * v.Vector.Y + Matrix.M[2][2] * v.Vector.Z;
        return r;
    }
    // Rotation by angle radians about axis.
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
        Matrix.M[0][0] = tx * axis.Vector.X + c;
        Matrix.M[1][0] = tx * axis.Vector.Y + sz;
        Matrix.M[2][0] = tx * axis.Vector.Z - sy;
        Matrix.M[0][1] = ty * axis.Vector.X - sz;
        Matrix.M[1][1] = ty * axis.Vector.Y + c;
        Matrix.M[2][1] = ty * axis.Vector.Z + sx;
        Matrix.M[0][2] = tz * axis.Vector.X + sy;
        Matrix.M[1][2] = tz * axis.Vector.Y - sx;
        Matrix.M[2][2] = tz * axis.Vector.Z + c;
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
        r.Vector.X = Matrix.M[0][0] * v.Vector.X + Matrix.M[1][0] * v.Vector.Y + Matrix.M[2][0] * v.Vector.Z;
        r.Vector.Y = Matrix.M[0][1] * v.Vector.X + Matrix.M[1][1] * v.Vector.Y + Matrix.M[2][1] * v.Vector.Z;
        r.Vector.Z = Matrix.M[0][2] * v.Vector.X + Matrix.M[1][2] * v.Vector.Y + Matrix.M[2][2] * v.Vector.Z;
        r.Vector.W = v.Vector.W;
        return r;
    }
    // Swaps rows and columns (PSP name).
    void transpose()
    {
        float t = Matrix.M[0][1];
        Matrix.M[0][1] = Matrix.M[1][0];
        Matrix.M[1][0] = t;
        t = Matrix.M[0][2];
        Matrix.M[0][2] = Matrix.M[2][0];
        Matrix.M[2][0] = t;
        t = Matrix.M[1][2];
        Matrix.M[1][2] = Matrix.M[2][1];
        Matrix.M[2][1] = t;
    }

    t3Matrix operator*(float scale) const
    {
        t3Matrix r;
        r.Matrix.M[0][0] = Matrix.M[0][0] * scale;
        r.Matrix.M[0][1] = Matrix.M[0][1] * scale;
        r.Matrix.M[0][2] = Matrix.M[0][2] * scale;
        r.Matrix.M[1][0] = Matrix.M[1][0] * scale;
        r.Matrix.M[1][1] = Matrix.M[1][1] * scale;
        r.Matrix.M[1][2] = Matrix.M[1][2] * scale;
        r.Matrix.M[2][0] = Matrix.M[2][0] * scale;
        r.Matrix.M[2][1] = Matrix.M[2][1] * scale;
        r.Matrix.M[2][2] = Matrix.M[2][2] * scale;
        return r;
    }
    // PSP name.
    t3Matrix& operator*=(float scale)
    {
        Matrix.M[0][0] *= scale;
        Matrix.M[0][1] *= scale;
        Matrix.M[0][2] *= scale;
        Matrix.M[1][0] *= scale;
        Matrix.M[1][1] *= scale;
        Matrix.M[1][2] *= scale;
        Matrix.M[2][0] *= scale;
        Matrix.M[2][1] *= scale;
        Matrix.M[2][2] *= scale;
        return *this;
    }
    // Replaces the matrix with its inverse: the adjugate over the determinant (SSX 3's). Returns the matrix:
    // cWorldLine::IntersectSubPatch multiplies with the result.
    t3Matrix& invert()
    {
        t3Matrix adj;
        adj.Matrix.M[0][0] = Matrix.M[1][1] * Matrix.M[2][2] - Matrix.M[1][2] * Matrix.M[2][1];
        adj.Matrix.M[0][1] = Matrix.M[2][1] * Matrix.M[0][2] - Matrix.M[2][2] * Matrix.M[0][1];
        adj.Matrix.M[0][2] = Matrix.M[0][1] * Matrix.M[1][2] - Matrix.M[0][2] * Matrix.M[1][1];
        adj.Matrix.M[1][0] = Matrix.M[2][0] * Matrix.M[1][2] - Matrix.M[2][2] * Matrix.M[1][0];
        adj.Matrix.M[1][1] = Matrix.M[0][0] * Matrix.M[2][2] - Matrix.M[0][2] * Matrix.M[2][0];
        adj.Matrix.M[1][2] = Matrix.M[1][0] * Matrix.M[0][2] - Matrix.M[1][2] * Matrix.M[0][0];
        adj.Matrix.M[2][0] = Matrix.M[1][0] * Matrix.M[2][1] - Matrix.M[1][1] * Matrix.M[2][0];
        adj.Matrix.M[2][1] = Matrix.M[2][0] * Matrix.M[0][1] - Matrix.M[2][1] * Matrix.M[0][0];
        adj.Matrix.M[2][2] = Matrix.M[0][0] * Matrix.M[1][1] - Matrix.M[0][1] * Matrix.M[1][0];
        float det = Matrix.M[0][0] * adj.Matrix.M[0][0] + Matrix.M[1][0] * adj.Matrix.M[0][1]
                    + Matrix.M[2][0] * adj.Matrix.M[0][2];
        det = 1.0f / det;
        *this = adj * det;
        return *this;
    }

    // PSP names (t3mat's anonymous union, as t3vect's and t4vect's): the elements by row and column, the nine in a row,
    // and the rows as vectors.
    union {
        /* 0x00 */ struct {
            float M[3][3];
        } Matrix;
        /* 0x00 */ struct {
            float M[9];
        } Array;
        /* 0x00 */ struct {
            t3vect XAxis;
            t3vect YAxis;
            t3vect ZAxis;
        } Rows;
    };
};

// The rotation part of a 4x4 matrix (a member of t4Matrix in SSX 3).
static inline t3Matrix as3Matrix(const t4Matrix& m)
{
    t3Matrix r;
    r.Matrix.M[0][0] = m.Rows[0].Vector.X;
    r.Matrix.M[0][1] = m.Rows[0].Vector.Y;
    r.Matrix.M[0][2] = m.Rows[0].Vector.Z;
    r.Matrix.M[1][0] = m.Rows[1].Vector.X;
    r.Matrix.M[1][1] = m.Rows[1].Vector.Y;
    r.Matrix.M[1][2] = m.Rows[1].Vector.Z;
    r.Matrix.M[2][0] = m.Rows[2].Vector.X;
    r.Matrix.M[2][1] = m.Rows[2].Vector.Y;
    r.Matrix.M[2][2] = m.Rows[2].Vector.Z;
    return r;
}

} // namespace ssx::online::tricky::game

#endif /* MATH_MATRIX3_H */
