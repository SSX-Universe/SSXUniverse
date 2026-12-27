// Copied from SSX (2000)'s decomp (intersect/pointqueries.cpp): changed only to run in SSX Online (// ONLINE:); the lights alone.
#include "ai/boarderhandler.h"
#include "outside.h"
#include "render/lightrecord.h"

namespace ssx::online::ssx1::ride {
// Keeps the three brightest lights: the value is the sum of the colour's parts.
static void keepBrightestLights(float* values, tBoarderRenderVector* colours, t4Vector* directions,
                              const t4Vector* direction, const tBoarderRenderVector* colour)
{
    float value = colour->Values[1] + colour->Values[2] + colour->Values[3];
    if (values[0] < value) {
        if (values[1] < value) {
            values[0] = values[1];
            colours[0] = colours[1];
            directions[0] = directions[1];
            if (values[2] < value) {
                values[1] = values[2];
                colours[1] = colours[2];
                directions[1] = directions[2];
                values[2] = value;
                colours[2] = *colour;
                directions[2] = *direction;
            } else {
                values[1] = value;
                colours[1] = *colour;
                directions[1] = *direction;
            }
        } else {
            values[0] = value;
            colours[0] = *colour;
            directions[0] = *direction;
        }
    }
}

// How much of a light arrives at a distance.
static inline float lightFalloff(int kind, float distance)
{
    ASSERT(kind >= 0);
    switch (kind) {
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
    ASSERT(kind == 0);
    return 1.0f;
}

static inline float dot(const t4Vector& a, const t3Vector& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z;
}

// The course's light at a point: the ambient colour, and the colours and directions of the three brightest of the
// node's lights.
void getCourseLight(cCourseData* table, const t4vect* position, tBoarderRenderVector* ambient,
                   tBoarderRenderVector* colours, tBoarderRenderVector* directions)
{
    *ambient = tBoarderRenderVector(1.0f, 0.0f, 0.0f, 0.0f);
    t4Vector* lightDirections = ps2_ptr_cast<t4Vector*>(directions);
    float values[3];
    for (int i = 0; i < 3; i++) {
        colours[i] = tBoarderRenderVector(0.0f, 0.0f, 0.0f, 0.0f);
        lightDirections[i] = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
        values[i] = 0.0f;
    }
    const t4Vector& point = *static_cast<const t4Vector*>(position);
    // ONLINE: the course says which lights reach the point, or on another game's what light there is.
    static thread_local std::vector<const tLightRecord*> lights;
    lights.clear();
    if (!table->findLights(point, lights, *ambient, colours[2], lightDirections[2])) {
        return;
    }
    for (const tLightRecord* light : lights) {
        switch (light->m_eLightType) {
        case 2: {
            t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
            float distance = ~direction;
            direction /= distance;
            float intensity = lightFalloff(light->Falloff, distance);
            tBoarderRenderVector colour(0.0f, light->Colour.Vector.X * intensity,
                                                     light->Colour.Vector.Y * intensity,
                                                     light->Colour.Vector.Z * intensity);
            keepBrightestLights(values, colours, lightDirections, &direction, &colour);
            break;
        }
        case 3:
            ASSERT(light->Falloff != 0 || light->ColourScale == 0.0f);
            ambient->Values[1] += light->Colour.Vector.X;
            ambient->Values[2] += light->Colour.Vector.Y;
            ambient->Values[3] += light->Colour.Vector.Z;
            break;
        case 0: {
            tBoarderRenderVector colour(0.0f, light->Colour.Vector.X, light->Colour.Vector.Y, light->Colour.Vector.Z);
            t4Vector direction = -t4Vector(light->m_fvDirection, 0.0f);
            keepBrightestLights(values, colours, lightDirections, &direction, &colour);
            break;
        }
        case 1: {
            t4Vector direction = t4Vector(light->m_fvWorldPos, 1.0f) - point;
            float distance = ~direction;
            direction /= distance;
            float cosine = -dot(direction, light->m_fvDirection);
            if (light->Cone < cosine) {
                float intensity = lightFalloff(light->Falloff, distance);
                intensity *= cosine / (light->Sharpness + (1.0f - light->Sharpness) * cosine);
                tBoarderRenderVector colour(0.0f, intensity * light->Colour.Vector.X,
                                                         intensity * light->Colour.Vector.Y,
                                                         intensity * light->Colour.Vector.Z);
                keepBrightestLights(values, colours, lightDirections, &direction, &colour);
            }
            break;
        }
        default:
            ASSERT(0);
            break;
        }
    }
}

} // namespace ssx::online::ssx1::ride
