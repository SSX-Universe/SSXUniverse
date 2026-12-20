// Copied from SSX 3 (the decomp's src/bx/cubicspline.cpp).
#include "common.h"
#include "bx/cubicspline.h"

namespace ssx::online::ssx3::game {

float cCSICubicSpline::evaluate(float x)
{
    float dx = x - X0;
    float a = A;
    float b = B;
    float c = C;
    float d = D;
    float dx2 = dx * dx;
    float result = c * dx + d;
    result += b * dx2;
    return dx * a * dx2 + result;
}

cCubicSplineInterpolant::cCubicSplineInterpolant()
{
    Initialized = 0;
    Loaded = 0;
    NumSplines = 0;
    CubicSplines = 0;
}

cCubicSplineInterpolant::~cCubicSplineInterpolant()
{
    purge();
}

// Allocates the splines between numSplines points.
void cCubicSplineInterpolant::initCommon(int numSplines)
{
    if (CubicSplines) {
        purge();
    }
    NumSplines = numSplines - 1;
    CubicSplines = new cCSICubicSpline[NumSplines];
    Initialized = 1;
    LoadingIndex = 0;
}

void cCubicSplineInterpolant::initAsNatural(int numSplines)
{
    initCommon(numSplines);
    Type = 0;
}

void cCubicSplineInterpolant::initAsClamped(int numSplines, float minX, float maxX)
{
    initCommon(numSplines);
    Type = 1;
    CubicSplines[0].X0 = minX;
    MaxX = maxX;
}

void cCubicSplineInterpolant::purge()
{
    if (CubicSplines) {
        delete[] CubicSplines;
        CubicSplines = 0;
    }
    Initialized = 0;
    Loaded = 0;
}

void cCubicSplineInterpolant::addPoint(float x, float y)
{
    // The points go into the splines' A/B until the last one, which lands in the last spline's C/D and
    // completes the set.
    if (LoadingIndex == NumSplines) {
        CubicSplines[LoadingIndex - 1].C = x;
        CubicSplines[LoadingIndex - 1].D = y;
        calculateSplines();
        Loaded = 1;
    } else {
        CubicSplines[LoadingIndex].A = x;
        CubicSplines[LoadingIndex].B = y;
        LoadingIndex++;
    }
}

// Solves for the coefficients of the natural (Type 0) or clamped (Type 1) cubic splines through the loaded
// points; a clamped spline's end slopes are CubicSplines[0].X0 and MaxX until this runs. Up to 255 splines.
void cCubicSplineInterpolant::calculateSplines()
{
    float x[256];
    float a[256];
    float h[256];
    float alpha[256];
    float l[256];
    float mu[256];
    float z[256];
    float b[256];
    float c[256];
    float d[256];
    int n = NumSplines;
    int i;
    for (i = 0; i < n; i++) {
        x[i] = CubicSplines[i].A;
        a[i] = CubicSplines[i].B;
    }
    x[n] = CubicSplines[n - 1].C;
    a[n] = CubicSplines[n - 1].D;
    for (i = 0; i < n; i++) {
        h[i] = x[i + 1] - x[i];
    }
    switch (Type) {
    case 0:
        for (i = 1; i < n; i++) {
            alpha[i] = 3.0f / h[i] * (a[i + 1] - a[i]) - 3.0f / h[i - 1] * (a[i] - a[i - 1]);
        }
        l[0] = 1.0f;
        mu[0] = 0.0f;
        z[0] = 0.0f;
        for (i = 1; i < n; i++) {
            l[i] = 2.0f * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
            mu[i] = h[i] / l[i];
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
        }
        l[n] = 1.0f;
        z[n] = 0.0f;
        c[n] = 0.0f;
        for (i = n - 1; i >= 0; i--) {
            c[i] = z[i] - mu[i] * c[i + 1];
            b[i] = (a[i + 1] - a[i]) / h[i] - h[i] * (c[i + 1] + 2.0f * c[i]) * (1.0f / 3.0f);
            d[i] = (c[i + 1] - c[i]) / (3.0f * h[i]);
        }
        break;
    case 1:
        alpha[0] = 3.0f * (a[1] - a[0]) / h[0] - 3.0f * CubicSplines[0].X0;
        alpha[n] = 3.0f * MaxX - 3.0f * (a[n] - a[n - 1]) / h[n - 1];
        for (i = 1; i < n; i++) {
            alpha[i] = 3.0f / h[i] * (a[i + 1] - a[i]) - 3.0f / h[i - 1] * (a[i] - a[i - 1]);
        }
        l[0] = 2.0f * h[0];
        mu[0] = 0.5f;
        z[0] = alpha[0] / l[0];
        for (i = 1; i < n; i++) {
            l[i] = 2.0f * (x[i + 1] - x[i - 1]) - h[i - 1] * mu[i - 1];
            mu[i] = h[i] / l[i];
            z[i] = (alpha[i] - h[i - 1] * z[i - 1]) / l[i];
        }
        l[n] = h[n - 1] * (2.0f - mu[n - 1]);
        z[n] = (alpha[n] - h[n - 1] * z[n - 1]) / l[n];
        c[n] = z[n];
        for (i = n - 1; i >= 0; i--) {
            c[i] = z[i] - mu[i] * c[i + 1];
            b[i] = (a[i + 1] - a[i]) / h[i] - h[i] * (c[i + 1] + 2.0f * c[i]) * (1.0f / 3.0f);
            d[i] = (c[i + 1] - c[i]) / (3.0f * h[i]);
        }
        break;
    }
    for (i = 0; i < n; i++) {
        CubicSplines[i].A = d[i];
        CubicSplines[i].B = c[i];
        CubicSplines[i].C = b[i];
        CubicSplines[i].D = a[i];
        CubicSplines[i].X0 = x[i];
    }
    MaxX = x[n];
    LastEvaluatedIndex = 0;
}

// Evaluates the spline that holds x: the last one used, its neighbours, or one found by binary search.
float cCubicSplineInterpolant::evaluate(float x)
{
    int last = NumSplines - 1;
    float* end;
    if (last == LastEvaluatedIndex) {
        end = &MaxX;
    } else {
        end = &CubicSplines[LastEvaluatedIndex + 1].X0;
    }
    cCSICubicSpline* spline = &CubicSplines[LastEvaluatedIndex];
    if (spline->X0 <= x && x <= *end) {
        return spline->evaluate(x);
    }
    if (x < spline->X0) {
        if (x < CubicSplines[1].X0) {
            LastEvaluatedIndex = 0;
            return CubicSplines->evaluate(x);
        }
    } else {
        if (LastEvaluatedIndex == last - 1) {
            LastEvaluatedIndex = last;
            return CubicSplines[last].evaluate(x);
        }
        if (x < CubicSplines[LastEvaluatedIndex + 2].X0) {
            LastEvaluatedIndex++;
            return CubicSplines[LastEvaluatedIndex].evaluate(x);
        }
    }
    int hi = last;
    int lo = 0;
    while (true) {
        int mid = (hi + lo) / 2;
        spline = &CubicSplines[mid];
        float start = spline->X0;
        float stop = mid < last ? CubicSplines[mid + 1].X0 : MaxX;
        if (start <= x) {
            if (x <= stop) {
                LastEvaluatedIndex = mid;
                return spline->evaluate(x);
            }
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
}

// Steps through the spline's range in 99 steps, evaluating it at each and discarding the values (what is left of a
// debug dump; a first loop over the same steps is empty). Nothing calls it.
void cCubicSplineInterpolant::SpewGraphPoints()
{
    float end = MaxX;
    float start = CubicSplines->X0;
    float step = (end - start) * 0.010101010091602802f;
    for (float firstPassT = start; firstPassT <= end; firstPassT += step) {
    }
    for (float sampleT = start; sampleT <= end; sampleT += step) {
        evaluate(sampleT);
    }
}

// No PSP counterpart (the PSP build dropped this loop): an accessor so the segment count is read per pass, as retail does.
static inline int getNumSplines(cCubicSplineInterpolant* spline)
{
    return spline->NumSplines;
}

// An empty loop over the segments: what remains of a debug dump of the spline numbers. Nothing calls it.
void cCubicSplineInterpolant::SpewSplineNumbers()
{
    for (int i = 0; i < getNumSplines(this); i++) {
    }
}

} // namespace ssx::online::ssx3::game
