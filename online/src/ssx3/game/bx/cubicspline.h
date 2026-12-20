// Copied from SSX 3 (the decomp's src/bx/cubicspline.h).
#ifndef BX_CUBICSPLINE_H
#define BX_CUBICSPLINE_H

#include "common.h"

namespace ssx::online::ssx3::game {

// One cubic segment (PSP layout). Size 0x14.
class cCSICubicSpline {
public:
    float evaluate(float x); // PSP name
    /* 0x00 */ float A;
    /* 0x04 */ float B;
    /* 0x08 */ float C;
    /* 0x0C */ float D;
    /* 0x10 */ float X0;
};

// Interpolates a set of cubic splines. Layout from the PSP build. Size 0xC; only what decompiled code uses
// is declared.
class cCubicSplineInterpolant {
public:
    cCubicSplineInterpolant();
    void calculateSplines(); // PSP name
    float evaluate(float x); // PSP name
    void addPoint(float x, float y); // PSP name
    ~cCubicSplineInterpolant();
    void initCommon(int numSplines);
    void initAsNatural(int numSplines);
    void initAsClamped(int numSplines, float minX, float maxX);
    void purge();
    void SpewSplineNumbers();
    void SpewGraphPoints();

    /* 0x0 */ unsigned int Type : 1; // 0 natural, 1 clamped
    /* 0x0 */ unsigned int Initialized : 1;
    /* 0x0 */ unsigned int Loaded : 1;
    /* 0x0 */ unsigned int LoadingIndex : 8;
    /* 0x0 */ unsigned int NumSplines : 8;
    /* 0x0 */ unsigned int LastEvaluatedIndex : 8;
    /* 0x4 */ float MaxX;
    /* 0x8 */ cCSICubicSpline* CubicSplines;
};

} // namespace ssx::online::ssx3::game

#endif /* BX_CUBICSPLINE_H */
