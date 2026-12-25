// Copied from SSX Tricky's decomp (math/vector.h): changed only to run in SSX Online (// ONLINE:).
#ifndef MATH_VECTOR_H
#define MATH_VECTOR_H

// EA's small vector types, declared as far as decompiled code needs them. The layout and the Vector.X/Y/Z
// member names follow the SSX 3 decomp's vector.h (PSP names): the components sit in a base without a
// constructor (t3vect, t4vect) and the vector class derives from it.

#include "math/eamath.h"

namespace ssx::online::tricky::game {
// The components of a t3Vector. Size 0xC.
struct t3Vector;
struct t3vect {
    union {
        /* 0x0 */ struct {
            float X;
            float Y;
            float Z;
        } Vector;
        /* 0x0 */ struct {
            float M[3];
        } Array;
    };

    // The components through a float reference, as t4vect has them (PSP names).
    float& x() { return Vector.X; }
    float& y() { return Vector.Y; }
    float& z() { return Vector.Z; }
    const float& x() const { return Vector.X; }
    const float& y() const { return Vector.Y; }
    const float& z() const { return Vector.Z; }

    // The dot product, the quotient, the length and the unit vector (PSP names).
    inline float operator*(const t3vect& v) const;
    inline t3Vector operator/(float scale) const;
    inline float operator~() const;
    inline t3Vector operator!() const;
};

struct t4Vector;
struct t4Matrix;

struct t3Vector : t3vect {
    t3Vector() {}
    t3Vector(float ix, float iy, float iz)
    {
        Vector.X = ix;
        Vector.Y = iy;
        Vector.Z = iz;
    }
    t3Vector& operator=(const t3Vector& v)
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        Vector.Z = v.Vector.Z;
        return *this;
    }
    t3Vector& operator=(const t3vect& v) // in the PSP build too
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        Vector.Z = v.Vector.Z;
        return *this;
    }
    // Takes x, y and z from a four-component vector (as in SSX 3).
    inline t3Vector& operator=(const t4Vector& v);
    // The operators below are SSX 3's.
    t3Vector operator+(const t3Vector& v) const
    {
        return t3Vector(Vector.X + v.Vector.X, Vector.Y + v.Vector.Y, Vector.Z + v.Vector.Z);
    }
    t3Vector operator-(const t3Vector& v) const
    {
        return t3Vector(Vector.X - v.Vector.X, Vector.Y - v.Vector.Y, Vector.Z - v.Vector.Z);
    }
    t3Vector operator-() const { return t3Vector(-Vector.X, -Vector.Y, -Vector.Z); }
    t3Vector operator*(float scale) const { return t3Vector(Vector.X * scale, Vector.Y * scale, Vector.Z * scale); }
    t3Vector& operator*=(float scale)
    {
        Vector.X *= scale;
        Vector.Y *= scale;
        Vector.Z *= scale;
        return *this;
    }
    t3Vector& operator+=(const t3Vector& v)
    {
        Vector.X += v.Vector.X;
        Vector.Y += v.Vector.Y;
        Vector.Z += v.Vector.Z;
        return *this;
    }
    t3Vector& operator-=(const t3Vector& v)
    {
        Vector.X -= v.Vector.X;
        Vector.Y -= v.Vector.Y;
        Vector.Z -= v.Vector.Z;
        return *this;
    }
    // The cross product (t3vect::operator% in the PSP build).
    t3Vector operator%(const t3Vector& v) const
    {
        return t3Vector(Vector.Y * v.Vector.Z - Vector.Z * v.Vector.Y, Vector.Z * v.Vector.X - Vector.X * v.Vector.Z,
                        Vector.X * v.Vector.Y - Vector.Y * v.Vector.X);
    }
};

inline float t3vect::operator~() const { return EA::Math::fSqrt(*this * *this); }
// The vector itself when its length is 0.
inline t3Vector t3vect::operator!() const
{
    float length = ~*this;
    if (length != 0.0f) {
        return *this / length;
    }
    return static_cast<const t3Vector&>(*this);
}
inline t4Vector& operator+=(t4Vector& a, const t4Vector& b);
// Descriptive name: a += b. Order matters for the match.
inline void translate(t4Vector& a, const t4Vector& b) { a += b; }

// Descriptive name: v times scale. Order matters for the match.
inline t3Vector scaled(const t3Vector& v, float scale);
inline t3Vector operator*(float scale, const t3Vector& v) { return scaled(v, scale); }
inline t3Vector scaled(const t3Vector& v, float scale)
{
    return t3Vector(v.Vector.X * scale, v.Vector.Y * scale, v.Vector.Z * scale);
}
// Order matters for the match.
inline float t3vect::operator*(const t3vect& v) const
{
    return Vector.X * v.Vector.X + Vector.Y * v.Vector.Y + Vector.Z * v.Vector.Z;
}
inline t3Vector t3vect::operator/(float scale) const
{
    float inverse = 1.0f / scale;
    return t3Vector(Vector.X * inverse, Vector.Y * inverse, Vector.Z * inverse);
}

// A 128-bit EE quadword (lq/sq).
struct alignas(16) tQuadWord { // ONLINE: for every compiler
    uint64_t a, b;
};

// The components of a t4Vector. Size 0x10, 16-byte aligned (the PS2 build copies it with lq/sq).
struct alignas(16) t4vect {
    union {
        /* 0x0 */ struct {
            float X;
            float Y;
            float Z;
            float W;
        } Vector;
        /* 0x0 */ struct {
            float M[4];
        } Array;
        /* 0x0 */ tQuadWord Quad;
    };

    float& operator[](int index) { return Array.M[index]; }

    // The components (PSP names).
    float& x() { return Vector.X; }
    float& y() { return Vector.Y; }
    float& z() { return Vector.Z; }
    float& w() { return Vector.W; }
    const float& x() const { return Vector.X; }
    const float& y() const { return Vector.Y; }
    const float& z() const { return Vector.Z; }
    const float& w() const { return Vector.W; }

    // A vector is copied as one quadword.
    t4vect& operator=(const t4vect& v)
    {
        Quad = v.Quad;
        return *this;
    }
};

struct alignas(16) t4Vector : t4vect {
    t4Vector(); // defined after tPose
    t4Vector(const t4Vector& v)
    {
        Quad = v.Quad;
    }
    // A row of a t4Matrix as a vector.
    t4Vector(const t4vect& v)
    {
        Quad = v.Quad;
    }
    t4Vector(const t3Vector& v, float w_)
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        Vector.Z = v.Vector.Z;
        Vector.W = w_;
    }
    t4Vector(float x_, float y_, float z_, float w_)
    {
        Vector.X = x_;
        Vector.Y = y_;
        Vector.Z = z_;
        Vector.W = w_;
    }
};

// A quaternion, real part first (PSP name). The functions that make a quaternion or use a t4Matrix are in math/quat.h.
struct tquat {
    tquat();
    tquat(float w, float x, float y, float z)
    {
        W = w;
        X = x;
        Y = y;
        Z = z;
    }
    // Descriptive name: sets the four parts of the rotation.
    inline tquat& set(float w, float x, float y, float z);
    tquat& operator=(const tquat& q)
    {
        X = q.X;
        Y = q.Y;
        Z = q.Z;
        W = q.W;
        return *this;
    }
    // Its rate of change under an angular velocity (PSP name).
    inline tquat deriv(const t4Vector& angVel) const;
    inline tquat operator*(float scale) const;
    // PSP name.
    tquat& operator+=(const tquat& q)
    {
        W += q.W;
        X += q.X;
        Y += q.Y;
        Z += q.Z;
        return *this;
    }
    inline tquat& operator*=(const tquat& q);
    // Scales it to unit length, or makes it no rotation when it is all zero (PSP name).
    inline void normalize();
    inline void rotate(const t4Vector& axis, float angle); // turns it by an angle about a unit axis (PSP name)
    // Turns it by the turn from one vector to the other (PSP name).
    void prerotateto(const t4Vector& from, const t4Vector& to);
    void rotateto(const t4Vector& from, const t4Vector& to); // PSP name
    inline void prerotate(const t4Vector& axis, float angle); // PSP name
    inline t3Vector xform(const t3Vector& v) const; // a vector rotated by it (PSP name)
    inline t4Vector xform(const t4Vector& v) const; // the same with w = 0 (SSX 3's)
    inline t4Vector invxform(const t4Vector& v) const; // PSP name; the inverse rotation
    inline tquat invert() const; // PSP name
    inline void getAngleAxis(float& angle, t4Vector& axis) const; // PSP name
    // The rotation as a matrix, moved to offset (SSX 3's tquat::matrix and tPose::matrix).
    inline void matrix(t4Matrix& m, const t4Vector& offset) const;
    inline void matrix(t4Matrix& m) const;

    // Descriptive name: the three imaginary parts as a vector.
    const t3Vector& imaginary() const { return reinterpret_cast<const t3Vector&>(X); }

    /* 0x0 */ float W;
    /* 0x4 */ float X;
    /* 0x8 */ float Y;
    /* 0xC */ float Z;
};

// A position and a rotation (SSX 3 name).
struct tPose {
    tPose() {}
    tPose(const t4Matrix& m);
    tPose(const t4Vector& p, const tquat& q) : Q(q) { P = p; }
    // Descriptive name: returns the rotation and the position as a matrix.
    t4Matrix toMatrix() const;

    /* 0x00 */ t4Vector P;
    /* 0x10 */ tquat Q;
};

// Order matters for the match.
inline t4Vector::t4Vector() {}

// The x, y and z of a vector, in place (descriptive name).
inline const t3Vector& asVector3(const t4Vector& v) { return reinterpret_cast<const t3Vector&>(v); }

inline t3Vector& t3Vector::operator=(const t4Vector& v)
{
    Vector.X = v.Vector.X;
    Vector.Y = v.Vector.Y;
    Vector.Z = v.Vector.Z;
    return *this;
}

inline t4Vector operator*(const t4Vector& a, float scale);
// Every component times scale. Order matters for the match.
inline t4Vector operator*(float scale, const t4Vector& a) { return a * scale; }

// EA's VU0 vector operators (SSX 3's).
// PORT: EA's VU0 operators as plain C++ (games/tricky/port), as in SSX 3's port.
inline t4Vector operator+(const t4Vector& a, const t4Vector& b)
{
    return t4Vector(a.Vector.X + b.Vector.X, a.Vector.Y + b.Vector.Y, a.Vector.Z + b.Vector.Z, a.Vector.W + b.Vector.W);
}

inline t4Vector operator-(const t4Vector& a, const t4Vector& b)
{
    return t4Vector(a.Vector.X - b.Vector.X, a.Vector.Y - b.Vector.Y, a.Vector.Z - b.Vector.Z, a.Vector.W - b.Vector.W);
}

inline t4Vector& operator+=(t4Vector& a, const t4Vector& b)
{
    a = a + b;
    return a;
}

inline t4Vector& operator-=(t4Vector& a, const t4Vector& b)
{
    a = a - b;
    return a;
}

inline t4Vector& operator*=(t4Vector& a, float scale)
{
    a = a * scale;
    return a;
}

inline t4Vector operator*(const t4Vector& a, float scale)
{
    return t4Vector(a.Vector.X * scale, a.Vector.Y * scale, a.Vector.Z * scale, a.Vector.W * scale);
}

// Order matters for the match.
inline tquat::tquat() {}

// PORT: the PS2 has no infinity or NaN: dividing by 0 gives the largest float (as SSX 3's port does).
inline float t4Divide(float a, float b) { return b != 0.0f ? a / b : (a < 0.0f ? -3.4028235e38f : 3.4028235e38f); }

inline t4Vector operator/(const t4Vector& a, float divisor)
{
    return a * t4Divide(1.0f, divisor);
}

inline t4Vector& operator/=(t4Vector& a, float divisor)
{
    a = a / divisor;
    return a;
}

// The dot product of all four components.
inline float operator*(const t4Vector& a, const t4Vector& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z + a.Vector.W * b.Vector.W;
}

// The cross product of x, y and z, with w set to 0.
inline t4Vector operator%(const t4Vector& a, const t4Vector& b)
{
    return t4Vector(a.Vector.Y * b.Vector.Z - a.Vector.Z * b.Vector.Y, a.Vector.Z * b.Vector.X - a.Vector.X * b.Vector.Z,
                    a.Vector.X * b.Vector.Y - a.Vector.Y * b.Vector.X, 0.0f);
}

// The length, not a bitwise complement.
inline float operator~(const t4Vector& a)
{
    return sqrtf(a * a);
}

// The vector scaled to unit length.
inline t4Vector operator!(const t4Vector& a)
{
    return a * t4Divide(1.0f, sqrtf(a * a));
}

// A box from its lowest to its highest corner (SSX 3's name). Size 0x20.
struct tBoundBox {
    // Grows the box to take in the point.
    void add(const t4Vector& point)
    {
        if (point.x() < MinPoint.x()) {
            MinPoint.x() = point.x();
        }
        if (point.y() < MinPoint.y()) {
            MinPoint.y() = point.y();
        }
        if (point.z() < MinPoint.z()) {
            MinPoint.z() = point.z();
        }
        if (point.x() > MaxPoint.x()) {
            MaxPoint.x() = point.x();
        }
        if (point.y() > MaxPoint.y()) {
            MaxPoint.y() = point.y();
        }
        if (point.z() > MaxPoint.z()) {
            MaxPoint.z() = point.z();
        }
    }

    /* 0x00 */ t4Vector MinPoint;
    /* 0x10 */ t4Vector MaxPoint;
};

} // namespace ssx::online::tricky::game

#endif /* MATH_VECTOR_H */
