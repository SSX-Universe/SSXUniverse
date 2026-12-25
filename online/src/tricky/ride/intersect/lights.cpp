// Copied from SSX Tricky's decomp (intersect/intersect.cpp): changed only to run in SSX Online (// ONLINE:); the lights alone.
#include "intersect/intersect.h"
#include "math/eamath.h"
#include "outside.h"
#include "render/lightrecord.h"

namespace ssx::online::tricky::ride {
void keepBrightestLights(float* brightnesses, tARGB* colours, t4Vector* directions,
                         const t4Vector* direction, const tARGB* colour)
{
    float brightness = EA::Math::fAbs(colour->R + colour->G + colour->B);
    if (brightnesses[0] < brightness) {
        if (brightnesses[1] < brightness) {
            brightnesses[0] = brightnesses[1];
            colours[0] = colours[1];
            directions[0] = directions[1];
            if (brightnesses[2] < brightness) {
                brightnesses[1] = brightnesses[2];
                colours[1] = colours[2];
                directions[1] = directions[2];
                brightnesses[2] = brightness;
                colours[2] = *colour;
                directions[2] = *direction;
            } else {
                brightnesses[1] = brightness;
                colours[1] = *colour;
                directions[1] = *direction;
            }
        } else {
            brightnesses[0] = brightness;
            colours[0] = *colour;
            directions[0] = *direction;
        }
    }
}


// Descriptive name: how much of a light is left at a distance. From 100 on it falls with the distance, its square or its cube.
inline float lightFalloff(int decayRate, float distance)
{
    switch (decayRate) {
    case 1:
        if (distance < 100.0f) {
            return 1.0f;
        }
        return 100.0f / distance;
    case 2:
        if (!(distance < 100.0f)) {
            return 10000.0f / (distance * distance);
        }
        break;
    case 3:
        if (!(distance < 100.0f)) {
            return 1000000.0f / (distance * distance * distance);
        }
        break;
    }
    return 1.0f;
}
// Descriptive name: base to the power of a whole number.
inline float power(float base, int exponent)
{
    float result = 1.0f;
    if (exponent == 0) {
        return result;
    }
    if (exponent < 0) {
        base = 1.0f / base;
        exponent = -exponent;
    }
    if (base == 0.0f) {
        return 0.0f;
    }
    for (;;) {
        if (exponent & 1) {
            result *= base;
        }
        exponent >>= 1;
        if (exponent == 0) {
            return result;
        }
        base *= base;
    }
}
// Descriptive name: a value kept between 0 and 1.
inline float clampUnit(float x)
{
    return (x < 0.0f ? 0.0f : x) > 1.0f ? 1.0f : (x < 0.0f ? 0.0f : x);
}
// Descriptive name: a colour times another, part by part.
inline void tintLight(tARGB& colour, const tARGB& tint)
{
    colour.A *= tint.A;
    colour.R *= tint.R;
    colour.G *= tint.G;
    colour.B *= tint.B;
}
// Descriptive name: adds a light's colour, scaled.
inline void addLight(tARGB& colour, const tLightRecord* light, float scale)
{
    colour.R += light->Colour.Vector.X * scale;
    colour.G += light->Colour.Vector.Y * scale;
    colour.B += light->Colour.Vector.Z * scale;
}

// 99.1%, see doc/problematic_functions.md
// The course's light at a point: the ambient colour, and the colours and directions of the three brightest lights.
void getLightsAt(cCourseData* table, const t4vect* position, tARGB* ambient, tARGB* colours, t4Vector* directions)
{
    *ambient = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    float brightnesses[3];
    int i;
    for (i = 0; i < 3; i++) {
        colours[i] = tARGB(0.0f, 0.0f, 0.0f, 0.0f);
        directions[i] = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
        brightnesses[i] = 0.0f;
    }
    const t4Vector& point = *static_cast<const t4Vector*>(position);
    // ONLINE: the course says which lights reach the point, or on another game's what light there is.
    static thread_local std::vector<const tLightRecord*> lights;
    lights.clear();
    if (!table->findLights(point, lights, *ambient, colours[2], directions[2])) {
        return;
    }
    const int count = static_cast<int>(lights.size());
    bool tinted = false;
    tARGB tint;
    {
        t3Vector black;
        black.Vector.X = 0.0f;
        black.Vector.Y = 0.0f;
        black.Vector.Z = 0.0f;
        tint.A = 1.0f;
        tint.R = black.Vector.X;
        tint.G = black.Vector.Y;
        tint.B = black.Vector.Z;
    }
    // First the lights that only change the colour of the others: they add up to the tint.
    for (i = 0; i < count; i++) {
        const tLightRecord* light = lights[i];
        if (light->m_iFlags & LIGHT_TINTS_OTHERS) {
            switch (light->m_eLightType) {
            case eNEWLight_Point: {
                t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
                float distance = ~direction;
                addLight(tint, light, lightFalloff(light->DecayRate, distance));
                tinted = true;
                break;
            }
            case eNEWLight_Spot: {
                t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
                float distance = ~direction;
                direction /= distance;
                float cosine = -(direction * t4Vector(light->m_fvDirection, 0.0f));
                if (light->SpotCosine < cosine) {
                    float intensity = lightFalloff(light->DecayRate, distance);
                    intensity *= power(cosine, static_cast<int>(light->SpotFalloff));
                    addLight(tint, light, intensity);
                    tinted = true;
                }
                break;
            }
            }
        }
    }
    if (tinted) {
        tint.R = clampUnit(tint.R + 1.0f);
        tint.G = clampUnit(tint.G + 1.0f);
        tint.B = clampUnit(tint.B + 1.0f);
    }
    // Then the lights themselves.
    for (i = 0; i < count; i++) {
        const tLightRecord* light = lights[i];
        if (!(light->m_iFlags & LIGHT_TINTS_OTHERS)) {
            switch (light->m_eLightType) {
            case eNEWLight_Point: {
                t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
                float distance = ~direction;
                direction /= distance;
                float intensity = lightFalloff(light->DecayRate, distance);
                tARGB colour(0.0f, light->Colour.Vector.X * intensity, light->Colour.Vector.Y * intensity,
                             light->Colour.Vector.Z * intensity);
                if (tinted && !(light->m_iFlags & LIGHT_NOT_TINTED)) {
                    tintLight(colour, tint);
                }
                keepBrightestLights(brightnesses, colours, directions, &direction, &colour);
                break;
            }
            case eNEWLight_Ambient:
                ambient->R += light->Colour.Vector.X;
                ambient->G += light->Colour.Vector.Y;
                ambient->B += light->Colour.Vector.Z;
                if (tinted && !(light->m_iFlags & LIGHT_NOT_TINTED)) {
                    tintLight(*ambient, tint);
                }
                break;
            case eNEWLight_Directional: {
                tARGB colour(0.0f, light->Colour.Vector.X, light->Colour.Vector.Y, light->Colour.Vector.Z);
                if (tinted && !(light->m_iFlags & LIGHT_NOT_TINTED)) {
                    tintLight(colour, tint);
                }
                t4Vector direction = -1.0f * t4Vector(light->m_fvDirection, 0.0f);
                keepBrightestLights(brightnesses, colours, directions, &direction, &colour);
                break;
            }
            case eNEWLight_Spot: {
                t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
                float distance = ~direction;
                direction /= distance;
                float cosine = -(direction * t4Vector(light->m_fvDirection, 0.0f));
                if (light->SpotCosine < cosine) {
                    float intensity = lightFalloff(light->DecayRate, distance);
                    intensity *= power(cosine, static_cast<int>(light->SpotFalloff));
                    tARGB colour(0.0f, intensity * light->Colour.Vector.X, intensity * light->Colour.Vector.Y,
                                 intensity * light->Colour.Vector.Z);
                    if (tinted && !(light->m_iFlags & LIGHT_NOT_TINTED)) {
                        tintLight(colour, tint);
                    }
                    keepBrightestLights(brightnesses, colours, directions, &direction, &colour);
                }
                break;
            }
            }
        }
    }
}

} // namespace ssx::online::tricky::ride
