// Copied from SSX (2000)'s decomp (math/vector.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.
#ifndef MATH_VECTOR_H
#define MATH_VECTOR_H

// EA's small vector types, declared as far as decompiled code needs them. The layout and the Vector.X/Y/Z
// member names follow the SSX 3 decomp's vector.h (PSP names): the components sit in a base without a
// constructor (t3vect, t4vect) and the vector class derives from it.

#include "math/eamath.h"

namespace ssx::online::ssx1::game {

// The components of a t3Vector. Size 0xC.
// A plain structure in this game, like t4vect and t2Vector, not SSX 3's union with an array: GCC 2.9 gives every access
// through a union alias set 0, so each store of a component made it load pointers and integers again. Retail doesn't.
struct t3vect {
    struct {
        float X;
        float Y;
        float Z;
    } Vector;

    t3vect() {}
    t3vect(const t3vect& v)
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        Vector.Z = v.Vector.Z;
    }
    float operator*(const t3vect& v) const; // the dot product, a real call in retail (0x00137140)
    t3vect operator/(float scale) const;    // also a real call (0x00137108)
    inline float operator~() const;         // the length (t3vect::operator~ in the PSP build)
};

struct t4Vector;
struct t4Matrix;

struct t3Vector : t3vect {
    t3Vector() {}
    // This game (SSX 2000) copies one member by member where it returns one by value (cRigidBody::setL in line in
    // cRollerNode::update), so the copy constructor is the programmer's, as the assignment is.
    t3Vector(const t3Vector& v)
    {
        Vector.X = v.Vector.X;
        Vector.Y = v.Vector.Y;
        Vector.Z = v.Vector.Z;
    }
    t3Vector(float ix, float iy, float iz)
    {
        Vector.X = ix;
        Vector.Y = iy;
        Vector.Z = iz;
    }
    // Descriptive name; tBlendedPose's constructor takes the vector's address first
    void set(float ix, float iy, float iz)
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
    // Dot product (defined out of line in render/lightman).
    float operator*(const t3Vector& v) const { return Vector.X * v.Vector.X + Vector.Y * v.Vector.Y + Vector.Z * v.Vector.Z; } // ONLINE: here
    // Every component divided by scale, as multiplied by its reciprocal (defined out of line in render/lightman).
    t3Vector operator/(float scale) const;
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

// A 128-bit EE quadword (lq/sq).
struct alignas(16) tQuadWord { // ONLINE: for every compiler
    uint64_t a, b;
};

// The components of a t4Vector. Size 0x10, 16-byte aligned (the PS2 build copies it with lq/sq).
struct alignas(16) t4vect {
    // PORT: a union with the quadword, as SSX Tricky's is, so that the port's copies are the same code.
    union {
        struct {
            float X;
            float Y;
            float Z;
            float W;
        } Vector;
        tQuadWord Quad;
    };

    // A store through this float reference can't alias a pointer, so GCC keeps the vector's address in a register
    // across it, as retail does in cPS2GraphicsMan::SetView(float, float, float, const t4Vector&).
    float& operator[](int index) { return (&Vector.X)[index]; }

    // The 16 bytes as one quadword (descriptive name).
    tQuadWord& quad() { return *ps2_ptr_cast<tQuadWord*>(this); }
    const tQuadWord& quad() const { return *ps2_ptr_cast<const tQuadWord*>(this); }
    float* elements() { return &Vector.X; }
    const float* elements() const { return &Vector.X; }

    // The components, with the same effect (named x(), y(), z() and w() in the PSP build).
    float& x() { return Vector.X; }
    float& y() { return Vector.Y; }
    float& z() { return Vector.Z; }
    float& w() { return Vector.W; }
    const float& x() const { return Vector.X; }
    const float& y() const { return Vector.Y; }
    const float& z() const { return Vector.Z; }
    const float& w() const { return Vector.W; }

    // The 16 bytes of another vector, by one lq and one sq (descriptive name). In this game (SSX 2000) the pair is
    // opaque to the compiler, as inline asm is: retail stores a vector and loads it back from the same place for the
    // next copy (cPath::intersectPath), never has the sq in a branch's delay slot (cPath::getPathPos), and gives the
    // pair a register of its own next to the VU0 operators' scratch register. With `Quad = v.Quad`, which is what
    // Tricky's source has here, none of the three comes out.
    // The source is an offsettable operand ("o"), like the operators': retail never reads a global vector with
    // lq %lo(symbol), it builds the address in a register first (cFE3DBoardObject, cFE3DCharCustScreen::onInput).
    void copyQuad(const t4vect& v)
    {
        Quad = v.Quad; // PORT
    }

    // Retail copies a vector with one lq and one sq.
    t4vect& operator=(const t4vect& v)
    {
        copyQuad(v);
        return *this;
    }
};

struct alignas(16) t4Vector : t4vect {
    t4Vector(); // defined after tPose
    // Retail also copies one with a single lq/sq when it returns one by value.
    t4Vector(const t4Vector& v)
    {
        copyQuad(v);
    }
    // A row of a t4Matrix as a vector.
    t4Vector(const t4vect& v)
    {
        copyQuad(v);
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

// A quaternion, real part first (PSP name). Its product, setter and prerotateto are real functions in retail; the
// product and the setter have more copies (0x1230F0 and 0x1231C0 in ai/boarder, 0x149F08), as inline functions get.
// The functions that make a quaternion or use a t4Matrix are in math/quat.h.
struct tquat {
    tquat();
    tquat(float w, float x, float y, float z)
    {
        W = w;
        X = x;
        Y = y;
        Z = z;
    }
    tquat& set(float w, float x, float y, float z); // the same (ai/boarder)
    tquat& setComponents(float w, float x, float y, float z); // the same (ai/boarderground)
    tquat& assignComponents(float w, float x, float y, float z); // the same (ai/motion/railslidemotion)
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
    inline tquat& operator*=(const tquat& q); // in line in cSpinControl::loseFocus
    // Scales it to unit length, or makes it no rotation when it is all zero (PSP name).
    inline void normalize();
    inline void rotate(const t4Vector& axis, float angle); // turns it by an angle about a unit axis (PSP name)
    // Turns it by the turn from one vector to the other (PSP name).
    void prerotateto(const t4Vector& from, const t4Vector& to);
    void rotateto(const t4Vector& from, const t4Vector& to); // 0x00250728 (PSP name)
    inline void prerotate(const t4Vector& axis, float angle); // PSP name
    inline t4Vector xform(const t4Vector& v) const; // the same with w = 0 (SSX 3's)
    inline tquat invert() const; // PSP name
    inline void getAngleAxis(float& angle, t4Vector& axis) const; // PSP name
    // The rotation as a matrix, moved to offset (SSX 3's tquat::matrix and tPose::matrix).
    inline void matrix(t4Matrix& m, const t4Vector& offset) const;
    inline void matrix(t4Matrix& m) const;

    // Descriptive name: the three imaginary parts as a vector. The members are plain floats, not a t3Vector: stores
    // through that one's union keep later loads below them, and retail has them above (cSpinControl::loseFocus).
    const t3Vector& imaginary() const { return reinterpret_cast<const t3Vector&>(X); }

    /* 0x0 */ float W;
    /* 0x4 */ float X;
    /* 0x8 */ float Y;
    /* 0xC */ float Z;
};

// A position and a rotation (SSX 3 name).
struct tPose {
    tPose() {}
    tPose(const t4Matrix& m); // 0x002504F0
    tPose(const t4Vector& p, const tquat& q) : Q(q) { P = p; }
    t4Matrix toMatrix() const; // as a matrix

    /* 0x00 */ t4Vector P;
    /* 0x10 */ tquat Q;
};

// The empty constructors come after tPose on purpose. GCC keeps an inline function's code as it is where it's defined,
// so tPose() has real calls to these two, while everything below has them in line. Retail shows that order in cRigidBody's
// constructor, which calls both for Pose but has those of its other vectors in line.
inline t4Vector::t4Vector() {}
inline tquat::tquat() {}

// The x, y and z of a vector, in place (descriptive name). Retail reads them one by one through a kept address; our
// compiler does that when an inline function returns the reference, but not with a cast in place.
inline const t3Vector& asVector3(const t4Vector& v) { return reinterpret_cast<const t3Vector&>(v); }

inline t3Vector& t3Vector::operator=(const t4Vector& v)
{
    Vector.X = v.Vector.X;
    Vector.Y = v.Vector.Y;
    Vector.Z = v.Vector.Z;
    return *this;
}

inline t4Vector operator*(const t4Vector& a, float scale);
// Every component times scale. In Tricky this is defined here, before the operator it uses, so that GCC keeps a real
// call to that one (Tricky has an out-of-line copy of operator*(const t4Vector&, float) in 34 units). This game
// (SSX 2000) has no such copies and the product in line both ways (path/basepath), so here it is defined after
// operator*(const t4Vector&, float), below.

// The vector reversed. Defined before the operator it uses, so GCC keeps a real call to that one: about fifteen units
// of this game do have an out-of-line copy of operator*(const t4Vector&, float) (the first at 0x1110C0), called with
// -1.0f (cBoarderSphereTree::Is2SidedTriCollision).
inline t4Vector operator-(const t4Vector& a) { return a * -1.0f; }

// EA's VU0 vector operators, inline asm in the original (the bodies are SSX 3's). Retail writes the result of the
// compound forms straight back to the left operand and the result of the others to a temporary. SSX 3's have a
// "memory" clobber; in this game GCC moves loads and stores across +, -, *, / and +=, -=, *= (as in
// cPS2GraphicsMan::DrawSprite), so those have none.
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

inline t4Vector operator*(float scale, const t4Vector& a) { return a * scale; }

// PORT: VU0's divide: by zero gives the largest number (games/ssx/port).
inline float t4Divide(float a, float b) { return b != 0.0f ? a / b : (a < 0.0f ? -3.4028235e38f : 3.4028235e38f); }

inline t4Vector operator/(const t4Vector& a, float divisor)
{
    return a * t4Divide(1.0f, divisor);
}

// Unlike operator/, this puts the quotient in vf5.
inline t4Vector& operator/=(t4Vector& a, float divisor)
{
    a = a / divisor;
    return a;
}

// The dot product of all four components (t4vect::operator* in the PSP build).
inline float operator*(const t4Vector& a, const t4Vector& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z + a.Vector.W * b.Vector.W;
}

// The cross product of x, y and z, with w set to 0 (SSX 3's; t4vect::operator% in the PSP build). All 69 of Tricky's
// copies
// have these six instructions.
inline t4Vector operator%(const t4Vector& a, const t4Vector& b)
{
    return t4Vector(a.Vector.Y * b.Vector.Z - a.Vector.Z * b.Vector.Y, a.Vector.Z * b.Vector.X - a.Vector.X * b.Vector.Z,
                    a.Vector.X * b.Vector.Y - a.Vector.Y * b.Vector.X, 0.0f);
}

// The length, not a bitwise complement (t4vect::operator~ in the PSP build). The nop after cfc2 is in all of Tricky's
// copies; SSX 3's have none.
inline float operator~(const t4Vector& a)
{
    return sqrtf(a * a);
}

// The vector scaled to unit length (t4vect::operator! in the PSP build).
inline t4Vector operator!(const t4Vector& a)
{
    return a * t4Divide(1.0f, sqrtf(a * a));
}

// A box from its lowest to its highest corner (SSX 3's, in its vector.h too). Size 0x20.
struct tBoundBox {
    // Grows the box to take in the point.
    // This game's form (tParticleEmitter::calcBoundBox): the box's member is read first, and the members are used
    // directly, not through x(), which changes what the compiler reloads after each test.
    void add(const t4Vector& point)
    {
        if (MinPoint.Vector.X > point.Vector.X) {
            MinPoint.Vector.X = point.Vector.X;
        }
        if (MinPoint.Vector.Y > point.Vector.Y) {
            MinPoint.Vector.Y = point.Vector.Y;
        }
        if (MinPoint.Vector.Z > point.Vector.Z) {
            MinPoint.Vector.Z = point.Vector.Z;
        }
        if (MaxPoint.Vector.X < point.Vector.X) {
            MaxPoint.Vector.X = point.Vector.X;
        }
        if (MaxPoint.Vector.Y < point.Vector.Y) {
            MaxPoint.Vector.Y = point.Vector.Y;
        }
        if (MaxPoint.Vector.Z < point.Vector.Z) {
            MaxPoint.Vector.Z = point.Vector.Z;
        }
    }

    /* 0x00 */ t4Vector MinPoint;
    /* 0x10 */ t4Vector MaxPoint;
};

} // namespace ssx::online::ssx1::game

#endif /* MATH_VECTOR_H */
