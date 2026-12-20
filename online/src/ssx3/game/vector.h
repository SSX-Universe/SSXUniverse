// Copied from SSX 3 (the decomp's include/vector.h).
#ifndef VECTOR_H
#define VECTOR_H

namespace ssx::online::ssx3::game {

// EA's small vector types. The PSP build derives t2Vector from t2vect, which holds the components (in an
// anonymous union there; only the plain components are declared here so far).
struct t2vect {
    /* 0x0 */ float x;
    /* 0x4 */ float y;
};

// A t2vect member initialised from a t2Vector is a slice: GCC builds the t2Vector in a temporary and copies it
// (tHUDPictureDB, built by the front end's static initialiser func_002127E8).
struct t2Vector : t2vect {
    t2Vector() {}
    t2Vector(float x_, float y_)
    {
        x = x_;
        y = y_;
    }
    inline t2Vector(const struct t3Vector& v); // the x and y of v (t2Vector(const t3vect&) in the PSP build)
    inline t2Vector(const struct t4Vector& v); // the x and y components (PSP signature); defined after t4Vector
    inline float operator~() const;           // length (t2vect::operator~); defined in eamath.h
    inline t2Vector operator!() const;        // unit vector (t2vect::operator!); defined in eamath.h

    t2Vector operator+(const t2Vector& v) const { return t2Vector(x + v.x, y + v.y); }
    t2Vector operator-(const t2Vector& v) const { return t2Vector(x - v.x, y - v.y); }
    t2Vector operator-() const { return t2Vector(-x, -y); }
    t2Vector operator*(float scale) const { return t2Vector(x * scale, y * scale); }
    t2Vector& operator+=(const t2Vector& v)
    {
        x += v.x;
        y += v.y;
        return *this;
    }

    static const t2Vector Zero; // t2vect::Zero in the PSP build
    static const t2Vector XAxis; // (1, 0)
    static const t2Vector YAxis; // (0, 1)
};

inline t2Vector operator*(float scale, const t2Vector& v) { return t2Vector(v.x * scale, v.y * scale); }

// Evaluates a four-point piecewise linear graph at x, clamped to its end values (PSP name).
inline float cfmGraphEval(const t2Vector* points, float x)
{
    if (x > points[1].x) {
        if (x > points[2].x) {
            if (x > points[3].x) {
                return points[3].y;
            }
            float x0 = points[2].x;
            float y0 = points[2].y;
            float x1 = points[3].x;
            float y1 = points[3].y;
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
        }
        float x0 = points[1].x;
        float y0 = points[1].y;
        float x1 = points[2].x;
        float y1 = points[2].y;
        return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
    }
    if (x < points[0].x) {
        return points[0].y;
    }
    float x0 = points[0].x;
    float y0 = points[0].y;
    float x1 = points[1].x;
    float y1 = points[1].y;
    return y0 + (y1 - y0) * (x - x0) / (x1 - x0);
}

struct t4Vector;

// The components of a t3Vector (PSP name). The PSP build holds them in an anonymous union (Vector.X/Y/Z, Array.M[3],
// Vect2) and declares the operators and the Zero/XAxis/YAxis/ZAxis constants here; only the plain components are
// declared so far. No constructor, so t3Matrix's Rows can hold it in a union. Size 0xC.
struct t3vect {
    /* 0x0 */ float x;
    /* 0x4 */ float y;
    /* 0x8 */ float z;
};

struct t3Vector : t3vect {
    t3Vector() {}
    t3Vector(float x_, float y_, float z_)
    {
        x = x_;
        y = y_;
        z = z_;
    }
    t3Vector operator+(const t3Vector& v) const { return t3Vector(x + v.x, y + v.y, z + v.z); }
    t3Vector operator-(const t3Vector& v) const { return t3Vector(x - v.x, y - v.y, z - v.z); }
    t3Vector operator*(float scale) const { return t3Vector(x * scale, y * scale, z * scale); } // t3vect::operator*(float)
    t3Vector operator-() const { return t3Vector(-x, -y, -z); } // t3vect::operator-()
    // t3vect::operator+=(const t3vect&) in the PSP build (0x257498).
    t3Vector& operator+=(const t3Vector& v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }
    // t3vect::operator-=(const t3vect&) in the PSP build (0x2574E4).
    t3Vector& operator-=(const t3Vector& v)
    {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }
    // The dot product (t3vect::operator*(const t3vect&) in the PSP build).
    float operator*(const t3Vector& v) const { return x * v.x + y * v.y + z * v.z; }
    // The cross product (t3vect::operator% in the PSP build).
    t3Vector operator%(const t3Vector& v) const { return t3Vector(y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x); }
    bool operator==(const t3Vector& v) const { return x == v.x && y == v.y && z == v.z; } // t3vect::operator==
    float operator~() const; // length (t3vect::operator~ in the PSP build)
    t3Vector operator!() const; // unit vector, or the vector itself when its length is 0 (t3vect::operator!)
    // The x, y and z of a four-component vector (t3Vector(const t4vect&) in the PSP build); defined after t4Vector.
    explicit inline t3Vector(const struct t4Vector& v);
    // Takes x, y and z from a four-component vector (operator=(const t3vect&) in the PSP build).
    inline t3Vector& operator=(const t4Vector& v);

    static const t3Vector Zero; // (0, 0, 0); t3vect::Zero in the PSP build
    static const t3Vector XAxis; // (1, 0, 0)
    static const t3Vector YAxis; // (0, 1, 0)
    static const t3Vector ZAxis; // (0, 0, 1)
};

inline t2Vector::t2Vector(const t3Vector& v)
{
    x = v.x;
    y = v.y;
}

// A 128-bit EE quadword (lq/sq, MMI registers): t4Vector::clear and t4Matrix::transpose.
struct alignas(16) tQuadWord {
    tQuadWord() {}
    tQuadWord(int) : a(0), b(0) {}
    long long a, b;
};

// The components of a t4Vector (PSP name). The PSP build holds them in an anonymous union (Vector.X/Y/Z/W,
// Array.M[4], Vect2, Vect3) and declares the operators and the Zero/Origin/XAxis/YAxis/ZAxis constants here; only
// the plain components are declared so far. No constructor, so t4Matrix's Rows can hold it in a union. Size 0x10,
// 16-byte aligned (the PS2 build copies it with lq/sq).
struct alignas(16) t4vect {
    /* 0x0 */ float x;
    /* 0x4 */ float y;
    /* 0x8 */ float z;
    /* 0xC */ float w;
};

struct alignas(16) t4Vector : t4vect {
    t4Vector() {} // empty in the original too: arrays of vectors run a constructor loop

    t4Vector(const t2Vector& v, float z_, float w_)
    {
        x = v.x;
        y = v.y;
        z = z_;
        w = w_;
    }

    // PSP t4Vector::t4Vector(const t3vect&, float)
    t4Vector(const t3Vector& v, float w_)
    {
        x = v.x;
        y = v.y;
        z = v.z;
        w = w_;
    }

    t4Vector(float x_, float y_, float z_, float w_)
    {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }

    inline void makeLength(float length); // PSP name: scales to the given length; defined after operator~
    // Zeroes all four components with one 128-bit store (t4vect::clear in the PSP build).
    void clear()
    {
        *reinterpret_cast<tQuadWord*>(this) = 0;
    }

    static const t4Vector Origin; // (0, 0, 0, 1); t4vect::Origin in the PSP build
    static const t4Vector Zero;   // (0, 0, 0, 0)
    static const t4Vector XAxis;  // (1, 0, 0, 0)
    static const t4Vector YAxis;  // (0, 1, 0, 0)
    static const t4Vector ZAxis;  // (0, 0, 1, 0)

    // PSP t4vect::operator==
    bool operator==(const t4Vector& v) const { return x == v.x && y == v.y && z == v.z && w == v.w; }
    // PSP t4vect::operator!=
    bool operator!=(const t4Vector& v) const { return x != v.x || y != v.y || z != v.z || w != v.w; }

    // Component i: 0-3 for x, y, z, w (PSP t4vect::operator[](int) const, which returns a copy). Returned by
    // reference: retail adds the index to the base as a pointer sum (base register first).
    const float& operator[](int i) const { return (&x)[i]; }

    // The component-wise product (t4vect::scale(const t4vect&) const in the PSP build).
    t4Vector scale(const t4Vector& s) const { return t4Vector(x * s.x, y * s.y, z * s.z, w * s.w); }

    inline void normalizeInPlace(); // PSP name; defined with the VU0 operators below
    inline t4Vector projectedOnto(const t4Vector& onto) const; // PSP name; defined after the dot product
};

inline t2Vector::t2Vector(const t4Vector& v)
{
    x = v.x;
    y = v.y;
}

// A quaternion (PSP name). setAxisAngle is defined in animation/animmodel.h.
struct t4Matrix;
struct tQuaternion;

struct tquat : public t4Vector {
    static const struct tQuaternion Identity; // (0, 0, 0, 1); PSP name and type
    tquat() {}
    void setAxisAngle(const t4Vector& axis, float angle);
    inline void setrotation(const t4Vector& axis, float angle); // PSP name; defined in eamath.h
    inline void rotate(const t4Vector& axis, float angle); // PSP name; defined in animation/animmodel.h
    tquat operator*(const t4Vector& q) const;
    inline tquat deriv(const t4Vector& angVel) const; // PSP name; the rate of change under angVel (VU0, below)
    t4Vector xform(const t4Vector& v) const;
    inline t4Vector invxform(const t4Vector& v) const; // PSP name; the inverse rotation (VU0, below)
    inline tquat invert() const; // PSP name; the inverse rotation (defined after tQuaternion)
    inline void getAngleAxis(float& angle, t4Vector& axis) const; // PSP name; defined after operator/
    void rotateto(const t4Vector& from, const t4Vector& to);    // PSP names; defined in bx/math3d.cpp
    void prerotateto(const t4Vector& from, const t4Vector& to);
    tquat slerp(float t, const tquat& other) const;
    inline void prerotate(const t4Vector& axis, float angle); // defined in animation/animmodel.h
    inline void normalize(); // PSP name; scales to unit length in place (VU0, below)
    inline void matrix(t4Matrix& m) const; // PSP name; the rotation as a matrix (VU0, below)
    // The rotated x axis (PSP tquat::getXAxis).
    t4Vector getXAxis() const
    {
        return t4Vector(1.0f - 2.0f * (y * y + z * z), 2.0f * (x * y + w * z), 2.0f * (x * z - w * y), 0.0f);
    }
    // The rotated y axis (PSP tquat::getYAxis).
    t4Vector getYAxis() const
    {
        return t4Vector(2.0f * (y * x - w * z), 1.0f - 2.0f * (z * z + x * x), 2.0f * (y * z + w * x), 0.0f);
    }
    // The rotated z axis (PSP tquat::getZAxis).
    t4Vector getZAxis() const
    {
        return t4Vector(2.0f * (z * x + w * y), 2.0f * (z * y - w * x), 1.0f - 2.0f * (x * x + y * y), 0.0f);
    }
};

// A quaternion with its own constructors (PSP name; derives from tquat there too).
struct tQuaternion : public tquat {
    tQuaternion() {}
    tQuaternion(const tquat& q) { *static_cast<tquat*>(this) = q; } // PSP signature
    tQuaternion(float w_, const t3Vector& v) // PSP signature and order
    {
        w = w_;
        x = v.x;
        y = v.y;
        z = v.z;
    }
    tQuaternion(float w_, float x_, float y_, float z_) // PSP signature: w first
    {
        w = w_;
        x = x_;
        y = y_;
        z = z_;
    }
};

// The inverse rotation (PSP tquat::invert): x, y and z negated. The PSP returns a tQuaternion; a tquat filled w
// first matches better here (cWipeoutControl::updateLaunch, cHandplantMotion::init).
inline tquat tquat::invert() const
{
    tquat result;
    result.w = w;
    result.x = -x;
    result.y = -y;
    result.z = -z;
    return result;
}

// The quaternion product (VU0 macro code on the PS2): the Hamilton product *this * q.
inline tquat tquat::operator*(const t4Vector& q) const
{
    tquat result;
    result.x = x * q.w + q.x * w + (y * q.z - z * q.y);
    result.y = y * q.w + q.y * w + (z * q.x - x * q.z);
    result.z = z * q.w + q.z * w + (x * q.y - y * q.x);
    result.w = w * q.w - x * q.x - y * q.y - z * q.z;
    return result;
}

// The rate of change of the rotation under the angular velocity angVel (tquat::deriv in the PSP build):
// 0.5 * angVel * q, with angVel taken as a pure quaternion.
inline tquat tquat::deriv(const t4Vector& angVel) const
{
    tquat result;
    result.x = 0.5f * (angVel.x * w + (angVel.y * z - angVel.z * y));
    result.y = 0.5f * (angVel.y * w + (angVel.z * x - angVel.x * z));
    result.z = 0.5f * (angVel.z * w + (angVel.x * y - angVel.y * x));
    result.w = -0.5f * (x * angVel.x + y * angVel.y + z * angVel.z);
    return result;
}

// Rotates a vector by the quaternion (tquat::xform in the PSP build): v + 2w(q x v) + 2 q x (q x v), w = 0.
inline t4Vector tquat::xform(const t4Vector& v) const
{
    float cx = y * v.z - z * v.y, cy = z * v.x - x * v.z, cz = x * v.y - y * v.x;
    float dx = y * cz - z * cy, dy = z * cx - x * cz, dz = x * cy - y * cx;
    return t4Vector(v.x + 2.0f * (w * cx + dx), v.y + 2.0f * (w * cy + dy), v.z + 2.0f * (w * cz + dz), 0.0f);
}

// Rotates a vector by the inverse of the quaternion (tquat::invxform): xform with the w terms subtracted.
inline t4Vector tquat::invxform(const t4Vector& v) const
{
    float cx = y * v.z - z * v.y, cy = z * v.x - x * v.z, cz = x * v.y - y * v.x;
    float dx = y * cz - z * cy, dy = z * cx - x * cz, dz = x * cy - y * cx;
    return t4Vector(v.x + 2.0f * (dx - w * cx), v.y + 2.0f * (dy - w * cy), v.z + 2.0f * (dz - w * cz), 0.0f);
}

inline t3Vector::t3Vector(const t4Vector& v)
{
    x = v.x;
    y = v.y;
    z = v.z;
}

inline t3Vector& t3Vector::operator=(const t4Vector& v)
{
    x = v.x;
    y = v.y;
    z = v.z;
    return *this;
}

// Four-component vector maths (VU0 macro code on the PS2). All four components take part, w included.
inline t4Vector operator-(const t4Vector& a, const t4Vector& b) { return t4Vector(a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w); }
inline t4Vector operator+(const t4Vector& a, const t4Vector& b) { return t4Vector(a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w); }
inline t4Vector operator*(const t4Vector& a, float scale) { return t4Vector(a.x * scale, a.y * scale, a.z * scale, a.w * scale); }

// The same scale with the factor first (operator*(float, const t4vect&) in the PSP build).
inline t4Vector operator*(float scale, const t4Vector& a) { return a * scale; }

// The negated vector (t4vect::operator-() const in the PSP build).
inline t4Vector operator-(const t4Vector& a) { return a * -1.0f; }

// PORT: the PS2 has no infinity or NaN: dividing by 0 gives the largest float, so a zero vector scaled to a length
// stays zero. Here 0 * infinity would be NaN, which then spreads (a rider touching an object at a depth of exactly 0).
#ifdef SSX3_PORT
inline float t4Divide(float a, float b) { return b != 0.0f ? a / b : (a < 0.0f ? -3.4028235e38f : 3.4028235e38f); }
#else
#define t4Divide(a, b) ((a) / (b))
#endif

// VU0 divides once (Q = 1 / divisor) and multiplies.
inline t4Vector operator/(const t4Vector& a, float divisor) { return a * t4Divide(1.0f, divisor); }

// The cross product of the x, y and z components, with w set to 0 (t4vect::operator% in the PSP build).
inline t4Vector operator%(const t4Vector& a, const t4Vector& b)
{
    return t4Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f);
}

inline t4Vector& operator+=(t4Vector& a, const t4Vector& b) { return a = a + b; }
inline t4Vector& operator-=(t4Vector& a, const t4Vector& b) { return a = a - b; }
inline t4Vector& operator*=(t4Vector& a, float scale) { return a = a * scale; }
inline t4Vector& operator/=(t4Vector& a, float divisor) { return a = a / divisor; }

// The sum of the squares of all four components (the VU0 code's accumulate).
inline float t4LengthSquared4(const t4Vector& a) { return a.x * a.x + a.y * a.y + a.z * a.z + a.w * a.w; }

// The length of the vector over all four components (t4vect::operator~ in the PSP build).
inline float operator~(const t4Vector& a) { return sqrtf(t4LengthSquared4(a)); }

// Scales the vector to the given length (t4vect::makeLength in the PSP build).
inline void t4Vector::makeLength(float length) { *this *= t4Divide(length, ~*this); }

// Scales the quaternion to unit length in place (tquat::normalize in the PSP build).
inline void tquat::normalize()
{
    float s = t4Divide(1.0f, sqrtf(t4LengthSquared4(*this)));
    x *= s;
    y *= s;
    z *= s;
    w *= s;
}

// The vector scaled to unit length (t4vect::operator! in the PSP build).
inline t4Vector operator!(const t4Vector& a) { return a * t4Divide(1.0f, sqrtf(t4LengthSquared4(a))); }

// Divides all four components by the length.
inline void t4Vector::normalizeInPlace() { *this = *this * t4Divide(1.0f, ~*this); }

// The dot product of all four components (t4vect::operator* in the PSP build).
inline float operator*(const t4Vector& a, const t4Vector& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

// The component of the vector along onto (t4vect::projectedOnto in the PSP build).
inline t4Vector t4Vector::projectedOnto(const t4Vector& onto) const { return onto * t4Divide(*this * onto, onto * onto); }

// An axis-aligned bounding box (names from the PSP debug info). Size 0x20.
struct tBoundBox {
    tBoundBox() {}
    // The box between two corners, with both w components 1. The 1.0f is one local, loaded before the corners
    // (cPS2ChunkResolve::resolve keeps it in its own register for all six boxes).
    tBoundBox(const t3Vector& min, const t3Vector& max)
    {
        float one = 1.0f;
        MinPoint.x = min.x;
        MinPoint.y = min.y;
        MinPoint.z = min.z;
        MinPoint.w = one;
        MaxPoint.x = max.x;
        MaxPoint.y = max.y;
        MaxPoint.z = max.z;
        MaxPoint.w = one;
    }
    // The box between two corners (PSP signature).
    tBoundBox(const t4Vector& min, const t4Vector& max) : MinPoint(min), MaxPoint(max) {}
    tBoundBox(const t4Vector& point)
    {
        MinPoint = point;
        MaxPoint = point;
    }
    t4Vector getCenter() { return (MinPoint + MaxPoint) * 0.5f; } // PSP name
    // True when the box between min and max overlaps this one, touching included (PSP name and spelling).
    bool isOverlaping(const t3Vector& min, const t3Vector& max) const
    {
        return MinPoint.x <= max.x && MaxPoint.x >= min.x && MinPoint.y <= max.y && MaxPoint.y >= min.y
            && MinPoint.z <= max.z && MaxPoint.z >= min.z;
    }
    // True when the boxes overlap, touching included (PSP name and spelling).
    bool isOverlaping(const tBoundBox& other) const
    {
        return MinPoint.x <= other.MaxPoint.x && MaxPoint.x >= other.MinPoint.x && MinPoint.y <= other.MaxPoint.y
            && MaxPoint.y >= other.MinPoint.y && MinPoint.z <= other.MaxPoint.z && MaxPoint.z >= other.MinPoint.z;
    }
    // Grows the box by amount on every side.
    // Grows the box to take in the point (PSP tBoundBox::add(const t4vect&)).
    void add(const t4Vector& point)
    {
        if (point.x < MinPoint.x) {
            MinPoint.x = point.x;
        }
        if (point.y < MinPoint.y) {
            MinPoint.y = point.y;
        }
        if (point.z < MinPoint.z) {
            MinPoint.z = point.z;
        }
        if (point.x > MaxPoint.x) {
            MaxPoint.x = point.x;
        }
        if (point.y > MaxPoint.y) {
            MaxPoint.y = point.y;
        }
        if (point.z > MaxPoint.z) {
            MaxPoint.z = point.z;
        }
    }
    void expand(float amount)
    {
        t4Vector delta;
        delta.x = amount;
        delta.y = amount;
        delta.z = amount;
        delta.w = 0.0f;
        MinPoint -= delta;
        MaxPoint += delta;
    }

    /* 0x00 */ t4Vector MinPoint;
    /* 0x10 */ t4Vector MaxPoint;
};

// A 3x3 matrix (PSP t3Matrix / t3mat). Size 0x24.
struct t3Matrix {
    static const t3Matrix Identity; // PSP name (t3mat::Identity)
    t3Matrix() {}
    // The nine elements column by column, matching t4Matrix's constructor.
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
    // A copy of Identity (PSP name).
    void setIdentity() { *this = Identity; }
    float* operator[](int row) { return Matrix.M[row]; }
    const float* operator[](int row) const { return Matrix.M[row]; }
    // The matrix times the x, y and z of v; w is passed through (PSP: t3mat::operator*(const t4vect&)).
    t4Vector operator*(const t4Vector& v) const
    {
        t4Vector r;
        r.x = Matrix.M[0][0] * v.x + Matrix.M[1][0] * v.y + Matrix.M[2][0] * v.z;
        r.y = Matrix.M[0][1] * v.x + Matrix.M[1][1] * v.y + Matrix.M[2][1] * v.z;
        r.z = Matrix.M[0][2] * v.x + Matrix.M[1][2] * v.y + Matrix.M[2][2] * v.z;
        r.w = v.w;
        return r;
    }
    // The matrix times v (PSP: t3mat::operator*(const t3vect&), inline there).
    t3Vector operator*(const t3Vector& v) const
    {
        t3Vector r;
        r.x = Matrix.M[0][0] * v.x + Matrix.M[1][0] * v.y + Matrix.M[2][0] * v.z;
        r.y = Matrix.M[0][1] * v.x + Matrix.M[1][1] * v.y + Matrix.M[2][1] * v.z;
        r.z = Matrix.M[0][2] * v.x + Matrix.M[1][2] * v.y + Matrix.M[2][2] * v.z;
        return r;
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
    // Replaces the matrix with its inverse: the adjugate over the determinant (PSP name).
    // The product in the order the vector product uses: (a * b) * v = b * (a * v) (PSP: t3mat::operator*(const t3mat&)).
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
    // Scales every element (PSP: t3mat::operator*=(float)).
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
    // Multiplies in place: *this = *this * o (PSP: t3mat::operator*=(const t3mat&)).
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
    // Rotation by angle radians about axis (PSP names: t3mat::setRotation and t3mat::rotate). Defined in eamath.h.
    inline void setRotation(const t3Vector& axis, float angle);
    inline void rotate(const t3Vector& axis, float angle);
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
    void invert()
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
    }

    // PSP names (t3mat's anonymous union): the elements by row and column, the 9 elements in a row, and the rows
    // as vectors.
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

// The PSP build derives t4Matrix from t4mat, which holds the elements in an anonymous union (below) and declares
// the operators; here they are all in t4Matrix. Size 0x40, 16-byte aligned. The rows are t4vects, which have no
// constructor: retail constructs matrices without the loop that four t4Vectors would need.
struct alignas(16) t4Matrix {
    t4Matrix() {} // empty, like t4Vector's: arrays of matrices run a constructor loop
    // PSP name (t4Matrix::t4Matrix(float x16)): the arguments fill the matrix a column at a time, the order of the
    // PSP constructor's stores.
    t4Matrix(float m00, float m10, float m20, float m30, float m01, float m11, float m21, float m31, float m02,
             float m12, float m22, float m32, float m03, float m13, float m23, float m33)
    {
        Matrix.M[0][0] = m00;
        Matrix.M[1][0] = m10;
        Matrix.M[2][0] = m20;
        Matrix.M[3][0] = m30;
        Matrix.M[0][1] = m01;
        Matrix.M[1][1] = m11;
        Matrix.M[2][1] = m21;
        Matrix.M[3][1] = m31;
        Matrix.M[0][2] = m02;
        Matrix.M[1][2] = m12;
        Matrix.M[2][2] = m22;
        Matrix.M[3][2] = m32;
        Matrix.M[0][3] = m03;
        Matrix.M[1][3] = m13;
        Matrix.M[2][3] = m23;
        Matrix.M[3][3] = m33;
    }
    t4Matrix(const t4Matrix& other) { memcpy(Matrix.M, other.Matrix.M, sizeof(Matrix.M)); }

    // PSP names (t4mat's anonymous union): the elements by row and column, the 16 elements in a row, and the rows
    // as vectors (the axes and the translation).
    union {
        /* 0x00 */ struct {
            float M[4][4];
        } Matrix;
        /* 0x00 */ struct {
            float M[16];
        } Array;
        /* 0x00 */ struct {
            t4vect XAxis;
            t4vect YAxis;
            t4vect ZAxis;
            t4vect Offset;
        } Rows;
    };

    static const t4Matrix Zero;
    static const t4Matrix Identity;

    // Copy of all four rows (t4Matrix::operator= in the PSP build).
    t4Matrix& operator=(const t4Matrix& other)
    {
        memmove(Matrix.M, other.Matrix.M, sizeof(Matrix.M));
        return *this;
    }

    // Scales every row (t4mat::operator*= in the PSP build).
    void operator*=(float scale)
    {
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) Matrix.M[i][j] *= scale;
    }

    // Each row scaled by one component of s: row 0 by s.x, row 1 by s.y, row 2 by s.z, row 3 by s.w
    // (t4mat::scale(const t4vect&) const in the PSP build).
    t4Matrix scale(const t4Vector& s) const
    {
        t4Matrix result;
        scale(s, result);
        return result;
    }

    // The same scaling, written straight into out.
    void scale(const t4Vector& s, t4Matrix& out) const
    {
        const float f[4] = {s.x, s.y, s.z, s.w};
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) out.Matrix.M[i][j] = Matrix.M[i][j] * f[i];
    }

    // Matrix product, rows of this times other (t4mat::operator*(const t4mat&) const in the PSP build): row i of
    // the result is this[i].x * other[0] + this[i].y * other[1] + this[i].z * other[2] + this[i].w * other[3].
    t4Matrix operator*(const t4Matrix& other) const
    {
        t4Matrix result;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                result.Matrix.M[i][j] = Matrix.M[i][0] * other.Matrix.M[0][j] + Matrix.M[i][1] * other.Matrix.M[1][j] +
                                         Matrix.M[i][2] * other.Matrix.M[2][j] + Matrix.M[i][3] * other.Matrix.M[3][j];
        return result;
    }
    // Rotation by the Euler angles in rot (x, then y, then z) with pos as the offset row (t4mat::makeAnimMat in the
    // PSP build). Defined in eamath.h.
    inline void makeAnimMat(const t3Vector& pos, const t3Vector& rot);
    // The derivative rotation for the Euler angles in rot, from y and z only (t4mat::makeAnimDerivMat in the PSP
    // build). Defined in eamath.h.
    inline void makeAnimDerivMat(const t3Vector& rot);
    // Rotation by angle radians about axis (unit length, w 0), with no offset (t4mat::setRotation in the PSP
    // build). Defined in eamath.h.
    inline void setRotation(const t4Vector& axis, float angle);
    // Rotates the matrix about axis by angle, keeping its offset (t4mat::preRotate in the PSP build). Defined in
    // eamath.h.
    inline void preRotate(const t4Vector& axis, float angle);

    // Moves the offset row to v * this (t4mat::translate in the PSP build; v.w is 1).
    void translate(const t4Vector& v)
    {
        float r[4];
        for (int j = 0; j < 4; j++)
            r[j] = v.x * Matrix.M[0][j] + v.y * Matrix.M[1][j] + v.z * Matrix.M[2][j] + v.w * Matrix.M[3][j];
        for (int j = 0; j < 4; j++) Matrix.M[3][j] = r[j];
    }
    // Rotates by angle about axis (t4mat::rotate in the PSP build). Defined in eamath.h.
    inline void rotate(const t4Vector& axis, float angle);

    // Product in place: row i becomes other[i].x * this[0] + other[i].y * this[1] + other[i].z * this[2] +
    // other[i].w * this[3], so this = other * this (t4mat::operator*=(const t4mat&) in the PSP build).
    void operator*=(const t4Matrix& other) { *this = other * *this; }
    // The first three rows (t4mat::getXAxis, getYAxis and getZAxis in the PSP build).
    t4Vector getXAxis() const { return static_cast<const t4Vector&>(Rows.XAxis); }
    t4Vector getYAxis() const { return static_cast<const t4Vector&>(Rows.YAxis); }
    t4Vector getZAxis() const { return static_cast<const t4Vector&>(Rows.ZAxis); }

    // The translation row (t4mat::getOffset in the PSP build).
    t4Vector getOffset() const { return static_cast<const t4Vector&>(Rows.Offset); }
    // The rotation part (PSP name).
    t3Matrix as3Matrix() const
    {
        t3Matrix r;
        r.Matrix.M[0][0] = Matrix.M[0][0];
        r.Matrix.M[0][1] = Matrix.M[0][1];
        r.Matrix.M[0][2] = Matrix.M[0][2];
        r.Matrix.M[1][0] = Matrix.M[1][0];
        r.Matrix.M[1][1] = Matrix.M[1][1];
        r.Matrix.M[1][2] = Matrix.M[1][2];
        r.Matrix.M[2][0] = Matrix.M[2][0];
        r.Matrix.M[2][1] = Matrix.M[2][1];
        r.Matrix.M[2][2] = Matrix.M[2][2];
        return r;
    }

    // Sets the translation row (t4mat::setOffset in the PSP build).
    void setOffset(const t4Vector& offset) { Rows.Offset = offset; }

    // Set the first three rows (t4mat::setXAxis, setYAxis and setZAxis in the PSP build).
    void setXAxis(const t4Vector& axis) { Rows.XAxis = axis; }
    void setYAxis(const t4Vector& axis) { Rows.YAxis = axis; }
    void setZAxis(const t4Vector& axis) { Rows.ZAxis = axis; }

    // Transposes the matrix in place (t4mat::transpose in the PSP build).
    void transpose()
    {
        for (int i = 0; i < 4; i++)
            for (int j = i + 1; j < 4; j++) {
                float t = Matrix.M[i][j];
                Matrix.M[i][j] = Matrix.M[j][i];
                Matrix.M[j][i] = t;
            }
    }
    // Inverts the matrix in place, assuming its first three rows are a rotation (t4mat::transposeInverse in the
    // PSP build). Defined after operator*(const t4Matrix&, const t4Vector&).
    inline void transposeInverse();

    // Takes v back through the matrix, assuming its first three rows are a rotation: removes the offset
    // (scaled by v.w) and multiplies by the transposed rotation (t4mat::invMult in the PSP build).
    t4Vector invMult(const t4Vector& v) const
    {
        t4Vector result;
        t4Vector d = v - v.w * getOffset();
        result.x = Matrix.M[0][0] * d.x + Matrix.M[0][1] * d.y + Matrix.M[0][2] * d.z;
        result.y = Matrix.M[1][0] * d.x + Matrix.M[1][1] * d.y + Matrix.M[1][2] * d.z;
        result.z = Matrix.M[2][0] * d.x + Matrix.M[2][1] * d.y + Matrix.M[2][2] * d.z;
        result.w = v.w;
        return result;
    }

    // Copy of the identity matrix (t4mat::setIdentity in the PSP build).
    void setIdentity() { *this = Identity; }
};

// Transforms a row vector by a matrix: v.x * m[0] + v.y * m[1] + v.z * m[2] + v.w * m[3]
// (t4mat::operator*(const t4vect&) in the PSP build).
inline t4Vector operator*(const t4Matrix& m, const t4Vector& v)
{
    const float(*r)[4] = m.Matrix.M;
    return t4Vector(v.x * r[0][0] + v.y * r[1][0] + v.z * r[2][0] + v.w * r[3][0],
                    v.x * r[0][1] + v.y * r[1][1] + v.z * r[2][1] + v.w * r[3][1],
                    v.x * r[0][2] + v.y * r[1][2] + v.z * r[2][2] + v.w * r[3][2],
                    v.x * r[0][3] + v.y * r[1][3] + v.z * r[2][3] + v.w * r[3][3]);
}

inline void t4Matrix::transposeInverse()
{
    float swap;
    swap = Matrix.M[0][1];
    Matrix.M[0][1] = Matrix.M[1][0];
    Matrix.M[1][0] = swap;
    swap = Matrix.M[0][2];
    Matrix.M[0][2] = Matrix.M[2][0];
    Matrix.M[2][0] = swap;
    swap = Matrix.M[1][2];
    Matrix.M[1][2] = Matrix.M[2][1];
    Matrix.M[2][1] = swap;
    t4Vector offset = -getOffset();
    offset.w = 0.0f;
    offset = *this * offset;
    offset.w = 1.0f;
    setOffset(offset);
}

// local * parent (local in parent space), with the translation of local scaled first (a global helper in the PSP
// build).
inline t4Matrix animscalemult(const t4Matrix& parent, const t4Matrix& local, const t4Vector& scale)
{
    t4Matrix scaled;
    scaled.Rows.XAxis = local.getXAxis();
    scaled.Rows.YAxis = local.getYAxis();
    scaled.Rows.ZAxis = local.getZAxis();
    t4Vector scaledOffset;
    t4Vector offset = local.getOffset();
    scaledOffset.x = offset.x * scale.x;
    scaledOffset.y = offset.y * scale.y;
    scaledOffset.z = offset.z * scale.z;
    scaledOffset.w = offset.w * scale.w;
    scaled.setOffset(scaledOffset);
    return scaled * parent;
}

// The rotation as a matrix: three rows from the quaternion (which must be unit length), then (0, 0, 0, 1)
// (tquat::matrix(t4mat&) const in the PSP build). The same block as tPose::matrix without the position.
inline void tquat::matrix(t4Matrix& m) const
{
    float x2 = 2.0f * x * x, y2 = 2.0f * y * y, z2 = 2.0f * z * z;
    float xy = 2.0f * x * y, yz = 2.0f * y * z, zx = 2.0f * z * x;
    float xw = 2.0f * x * w, yw = 2.0f * y * w, zw = 2.0f * z * w;
    float(*r)[4] = m.Matrix.M;
    r[0][0] = 1.0f - y2 - z2; r[0][1] = xy + zw;        r[0][2] = zx - yw;        r[0][3] = 0.0f;
    r[1][0] = xy - zw;        r[1][1] = 1.0f - z2 - x2; r[1][2] = yz + xw;        r[1][3] = 0.0f;
    r[2][0] = zx + yw;        r[2][1] = yz - xw;        r[2][2] = 1.0f - x2 - y2; r[2][3] = 0.0f;
    r[3][0] = 0.0f;           r[3][1] = 0.0f;           r[3][2] = 0.0f;           r[3][3] = 1.0f;
}
// A bone's pose: position, then rotation (a quaternion, not declared yet). Size 0x20.
// Four floats read as a vector or a quaternion (PSP names; cAnimModel::compile reads its bones' rest pose so).
inline const t4Vector& as4Vector(const float* f) { return *reinterpret_cast<const t4Vector*>(f); }
inline const tQuaternion& asQuaternion(const float* f) { return *reinterpret_cast<const tQuaternion*>(f); }

struct tPose {
    /* 0x00 */ t4Vector P;
    /* 0x10 */ t4Vector Q;

    static const tPose Identity;

    tPose() {}
    // The pose with a transform matrix's position and rotation (in bx/math3d).
    tPose(const t4Matrix& m);
    // PSP signature.
    tPose(const t4Vector& p, const tQuaternion& q)
    {
        P = p;
        Q = q;
    }

    // No rotation, at the origin (PSP tPose::setIdentity).
    void setIdentity()
    {
        Q = tQuaternion(1.0f, 0.0f, 0.0f, 0.0f);
        P = t4Vector::Origin;
    }
    // v turned by Q and, for a point (w not 0), moved by P (PSP tPose::xform).
    t4Vector xform(const t4Vector& v) const
    {
        if (v.w == 0.0f) {
            return static_cast<const tquat&>(Q).xform(v);
        }
        return static_cast<const tquat&>(Q).xform(v - t4Vector::Origin) + P;
    }
    // Moves P by v turned by Q (PSP tPose::translate).
    void translate(const t4Vector& v) { P += static_cast<const tquat&>(Q).xform(v); }
    inline void rotate(const t4Vector& axis, float angle); // defined in animation/animmodel.h
    // The inverse pose (PSP tPose::invert): the inverse rotation, and the position turned back by it and negated.
    tPose invert() const
    {
        tPose result;
        result.Q = static_cast<const tquat&>(Q).invert();
        result.P = -static_cast<const tquat&>(result.Q).xform(P - t4Vector::Origin) + t4Vector::Origin;
        return result;
    }
    // PSP tPose::operator==: the rotation, then the position.
    bool operator==(const tPose& other) const { return Q == other.Q && P == other.P; }

    // The pose as a matrix: the rotation rows from Q (which must be unit length), then P as the offset row
    // (VU0; tPose::matrix(t4Matrix&) const in the PSP build). noreorder inside the block: retail never lets the
    // assembler move the last sqc2 into a following delay slot.
    void matrix(t4Matrix& m) const
    {
        static_cast<const tquat&>(Q).matrix(m);
        *reinterpret_cast<t4Vector*>(m.Matrix.M[3]) = P;
    }
};

// b's pose placed in a's frame (operator*(const tPose&, const tPose&) in the PSP build).
inline tPose operator*(const tPose& a, const tPose& b)
{
    tPose result;
    result.Q = static_cast<const tquat&>(a.Q) * b.Q;
    result.P = static_cast<const tquat&>(a.Q).xform(b.P - t4Vector::Origin) + a.P;
    return result;
}

} // namespace ssx::online::ssx3::game

#endif /* VECTOR_H */
