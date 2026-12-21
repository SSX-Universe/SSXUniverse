// Copied from SSX 3 (the decomp's src/object/uvscrollmodifier.cpp).
#include "common.h"
#include "outside.h"
#include "object/modifierblock.h"
#include "eamath.h"
#include "animation/animmodel.h"
#include "confman/cfm_def.h"
#include "vector.h"
#include "argb.h"
#include "object/objnode.h"

namespace ssx::online::ssx3::game {

cUVScrollModifier::cUVScrollModifier(const tAddUVScrollData& data)
{
    On = true;
    Type = data.Type;
    UV.x = data.UStart;
    UV.y = data.VStart;
    TimeOn = data.TimeOn;
    TimeOff = data.TimeOff;
    Time = 0.0f;
    Angle = 0.0f;
    AngVel = data.AngVel * (1.0f / cAppMan::getAppMan()->getTimerHz());
    Axis = t4Vector(data.AxisX, data.AxisY, data.AxisZ, 0.0f);
    UVScroll.x = data.UScroll;
    UVScroll.y = data.VScroll;
}

// The whole object is saved in the replay.
void cUVScrollModifier::update()
{
    const float tick = tickStep(1.0f);
    if (TimeOn > 0.0f || TimeOff > 0.0f) {
        Time += 1.0f / cAppMan::getAppMan()->getTimerHz();
        if (On) {
            if (AngVel != 0.0f) {
                Angle += AngVel;
                // Retail compares with +2pi both ways (probably meant -2pi).
                if (AngVel >= 2.0f * EA::Math::kPi) {
                    AngVel -= 2.0f * EA::Math::kPi;
                } else if (AngVel <= 2.0f * EA::Math::kPi) {
                    AngVel += 2.0f * EA::Math::kPi;
                }
            }
            if (Time >= TimeOn) {
                Time = 0.0f;
                if (Time < TimeOff) {
                    On = false;
                }
                if (Type == 2 || Type == 6) {
                    UVScroll = -UVScroll;
                }
            }
            if (On) {
                if (Type == 6) {
                    // The speed ramps up to the middle of the on time and back down.
                    if (UVScroll.x < 0.0f) {
                        if (Time < TimeOn * 0.5f) {
                            UV += UVScroll * tick * Time * (1.0f / TimeOn);
                        } else {
                            UV += UVScroll * tick * (TimeOn - Time) * (1.0f / TimeOn);
                        }
                    } else {
                        float left = TimeOn - Time;
                        if (left < TimeOn * 0.5f) {
                            UV += UVScroll * tick * left * (1.0f / TimeOn);
                        } else {
                            UV += UVScroll * tick * (TimeOn - left) * (1.0f / TimeOn);
                        }
                    }
                } else {
                    UV += UVScroll * tick;
                }
                if (UV.x > 1.0f) {
                    UV.x -= 1.0f;
                } else if (UV.x < -1.0f) {
                    UV.x += 1.0f;
                }
                if (UV.y > 1.0f) {
                    UV.y -= 1.0f;
                } else if (UV.y < -1.0f) {
                    UV.y += 1.0f;
                }
            }
        } else if (TimeOff <= Time) {
            Time = 0.0f;
            if (TimeOn > 0.0f) {
                On = true;
            }
        }
    }
}

// The signals set the scroll speed (200, 201), the on and off times (202, 203) and the offset (204, 205);
// values out of range are ignored.
void cUVScrollModifier::signal(int signal, float value)
{
    if (signal == 200 || signal == 201) {
        if (value >= -1.0f && value <= 1.0f) {
            if (signal == 201) {
                UVScroll.x = value;
            } else {
                UVScroll.y = value;
            }
        }
    } else if (signal == 202 || signal == 203) {
        if (value >= 0.0f && value <= 60.0f) {
            if (signal == 202) {
                TimeOn = value;
            } else {
                TimeOff = value;
            }
        }
    } else if (signal == 204 || signal == 205) {
        if (value >= -4.0f && value <= 4.0f) {
            if (signal == 204) {
                UV.x = value;
            } else {
                UV.y = value;
            }
        }
    }
}

// A rotation about Axis by Angle (when there is one), moved by the scroll offset.
const t4Matrix* cUVScrollModifier::getTextureMat(t4Matrix& mat) const
{
    if (Angle != 0.0f) {
        float s;
        float c;
        EA::Math::fSinCos(Angle, s, c);
        float t = 1.0f - c;
        float tx = t * Axis.x;
        float ty = t * Axis.y;
        float tz = t * Axis.z;
        float sx = s * Axis.x;
        float sy = s * Axis.y;
        float sz = s * Axis.z;
        mat.Matrix.M[0][0] = tx * Axis.x + c;
        mat.Matrix.M[1][0] = tx * Axis.y + sz;
        mat.Matrix.M[2][0] = tx * Axis.z - sy;
        mat.Matrix.M[3][0] = 0.0f;
        mat.Matrix.M[0][1] = ty * Axis.x - sz;
        mat.Matrix.M[1][1] = ty * Axis.y + c;
        mat.Matrix.M[2][1] = ty * Axis.z + sx;
        mat.Matrix.M[3][1] = 0.0f;
        mat.Matrix.M[0][2] = tz * Axis.x + sy;
        mat.Matrix.M[1][2] = tz * Axis.y - sx;
        mat.Matrix.M[2][2] = tz * Axis.z + c;
        mat.Matrix.M[3][2] = 0.0f;
        mat.Matrix.M[0][3] = 0.0f;
        mat.Matrix.M[1][3] = 0.0f;
        mat.Matrix.M[2][3] = 0.0f;
        mat.Matrix.M[3][3] = 1.0f;
    } else {
        mat.setIdentity();
    }
    mat.Matrix.M[3][0] = UV.x;
    mat.Matrix.M[3][1] = UV.y;
    return &mat;
}

// The Catmull-Rom spline basis (cFlexRailNode), stored a column at a time.
t4Matrix CatmullRom(-0.5f, 1.5f, -1.5f, 0.5f, 1.0f, -2.5f, 2.0f, -0.5f, -0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);

} // namespace ssx::online::ssx3::game
