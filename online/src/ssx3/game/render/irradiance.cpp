// Copied from SSX 3 (the decomp's src/render/irradiance.cpp).
#include "common.h"
#include <string.h>
#include "render/irradiance.h"
#include "outside.h"
#include "render/ps2graphicsman.h"
#include "world/chunkresolve.h"
#include "eamath.h"
#include "render/bxps2tex.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

void cIrradiance::Clear()
{
    for (int i = 0; i < 10; i++) {
        Row(i).x = Row(i).y = Row(i).z = Row(i).w = 0.0f;
    }
}

// Component c of row k comes from values[3k + c]; row 2 is row 1 negated.
void cIrradiance::SetCoefficients(const float* values)
{
    for (int i = 0; i < 4; i++) {
        Data[0][i] = values[0];
        Data[1][i] = values[3];
        Data[2][i] = -values[3];
        Data[3][i] = values[6];
        Data[4][i] = values[9];
        Data[5][i] = values[12];
        Data[6][i] = values[15];
        Data[7][i] = values[18];
        Data[8][i] = values[21];
        Data[9][i] = values[24];
        values++;
    }
}

// Adds a light of colour from direction (x, y, z), weighted by scale. Each colour channel is projected onto the
// nine spherical-harmonic basis functions (the Y00..Y22 constants), then convolved with the cosine lobe into the
// ten rows (row 2 takes the negated x^2 - y^2 term).
void cIrradiance::AddDirectional(float scale, float x, float y, float z, const t3Vector& colour)
{
    float x2y2 = x * x - y * y;
    for (int i = 0; i < 3; i++) {
        float c = (&colour.x)[i] * scale;
        float sh[9];
        float k = c * 0.282095f;
        sh[0] = k;
        k = c * 0.488603f;
        float ly = k * y;
        float lz = k * z;
        float lx = k * x;
        sh[1] = ly;
        sh[2] = lz;
        sh[3] = lx;
        k = c * 1.092548f;
        float xy = k * x * y;
        float yz = k * y * z;
        float xz = k * x * z;
        sh[4] = xy;
        sh[5] = yz;
        sh[7] = xz;
        k = c * 0.315392f;
        float zz = k * (z * (3.0f * z) - 1.0f);
        sh[6] = zz;
        xy *= 0.858086f;
        xz *= 0.858086f;
        yz *= 0.858086f;
        ly *= 1.023328f;
        lz *= 1.023328f;
        lx *= 1.023328f;
        k = c * 0.546274f;
        float xx = k * x2y2;
        sh[8] = xx;
        Data[0][i] += sh[0] * 0.886227f - zz * 0.247708f;
        Data[1][i] += xx * 0.429043f;
        Data[2][i] -= xx * 0.429043f;
        Data[3][i] += zz * 0.743125f;
        Data[4][i] += xy;
        Data[5][i] += xz;
        Data[6][i] += yz;
        Data[7][i] += lx;
        Data[8][i] += ly;
        Data[9][i] += lz;
    }
}

// Adds a full-strength light of colour from dir (cRider::SetRiderLights calls it once per light).
void cIrradiance::AddDirectional(const t4Vector& dir, const t3Vector& colour)
{
    AddDirectional(1.0f, dir.x, dir.y, dir.z, colour);
}

void cIrradiance::AddAmbient(const t3Vector& colour)
{
    Row(0).x += colour.x;
    Row(0).y += colour.y;
    Row(0).z += colour.z;
}

// Adds other, each row scaled by scale times the colour (its y, z, w and x scaling the rows' x, y, z and w).
void cIrradiance::AddScaled(const cIrradiance& other, const t4Vector& colour, float scale)
{
    float w = scale * colour.x;
    float x = scale * colour.y;
    float y = scale * colour.z;
    float z = scale * colour.w;
    for (int i = 0; i < 10; i++) {
        Row(i).x += other.Row(i).x * x;
        Row(i).y += other.Row(i).y * y;
        Row(i).z += other.Row(i).z * z;
        Row(i).w += other.Row(i).w * w;
    }
}

void cIrradiance::AddScaledSun(const cIrradiance& other, float scale)
{
    const float* src = &other.Row(0).w;
    float* dst = &Row(0).w;
    for (int i = 0; i < 10; i++) {
        *dst += *src * scale;
        src += 4;
        dst += 4;
    }
}

void cIrradiance::Tint(const t4Vector& colour)
{
    for (int i = 0; i < 10; i++) {
        Row(i).x *= colour.y;
        Row(i).y *= colour.z;
        Row(i).z *= colour.w;
        Row(i).w *= colour.x;
    }
}

void cIrradiance::Scale(const t4Vector& colour, float scale)
{
    for (int i = 0; i < 10; i++) {
        Row(i).x = Row(i).x * scale * colour.y;
        Row(i).y = Row(i).y * scale * colour.z;
        Row(i).z = Row(i).z * scale * colour.w;
        Row(i).w = Row(i).w * scale * colour.x;
    }
}

cIrradiance operator+(const cIrradiance& a, const cIrradiance& b)
{
    cIrradiance result;
    for (int i = 0; i < 10; i++) {
        result.Row(i) = a.Row(i) + b.Row(i);
    }
    return result;
}

cIrradiance operator*(const cIrradiance& irradiance, float scale)
{
    cIrradiance result;
    for (int i = 0; i < 10; i++) {
        result.Row(i) = irradiance.Row(i) * scale;
    }
    return result;
}

cIrradiance& cIrradiance::operator*(float scale)
{
    for (int i = 0; i < 10; i++) {
        Row(i) *= scale;
    }
    return *this;
}

// 57.06%, same behaviour: register allocation only (retail's local-alloc gives r1 a register and spills m01);
// see docs/problematic_functions.md.
// Rotates the lighting of channels first to last by rotation. Rows 7 to 9 are the linear terms, a vector;
// rows 1 to 6 are the quadratic form (the three squares, then the three cross terms).
void cIrradiance::Rotate(const t3Matrix& rotation, int first, int last)
{
    float m00 = rotation[0][0];
    float m01 = rotation[0][1];
    float m02 = rotation[0][2];
    float m10 = rotation[1][0];
    float m11 = rotation[1][1];
    float m12 = rotation[1][2];
    float m20 = rotation[2][0];
    float m21 = rotation[2][1];
    float m22 = rotation[2][2];
    for (int i = first; i <= last; i++) {
        float r1 = Data[1][i];
        float r2 = Data[2][i];
        float r3 = Data[3][i];
        float r4 = Data[4][i];
        float r5 = Data[5][i];
        float r6 = Data[6][i];
        float r7 = Data[7][i];
        float r8 = Data[8][i];
        float r9 = Data[9][i];
        Data[1][i] = r2 * m01 * m01 + r3 * m02 * m02 + r4 * m00 * m01 + r1 * m00 * m00 + r6 * m01 * m02
                     + r5 * m00 * m02;
        Data[2][i] = r6 * m11 * m12 + r5 * m10 * m12 + r2 * m11 * m11 + r3 * m12 * m12 + r1 * m10 * m10
                     + r4 * m10 * m11;
        Data[3][i] = r3 * m22 * m22 + r5 * m20 * m22 + r4 * m20 * m21 + r2 * m21 * m21 + r1 * m20 * m20
                     + r6 * m21 * m22;
        Data[4][i] = r4 * m10 * m01 + 2.0f * r2 * m01 * m11 + r5 * m00 * m12 + 2.0f * r3 * m02 * m12
                     + r6 * m11 * m02 + r6 * m01 * m12 + r5 * m10 * m02 + r4 * m00 * m11 + 2.0f * r1 * m00 * m10;
        Data[5][i] = r4 * m20 * m01 + r6 * m21 * m02 + r4 * m00 * m21 + r5 * m00 * m22 + 2.0f * r1 * m00 * m20
                     + 2.0f * r2 * m01 * m21 + 2.0f * r3 * m02 * m22 + r5 * m20 * m02 + r6 * m01 * m22;
        Data[6][i] = 2.0f * r1 * m10 * m20 + r4 * m10 * m21 + r5 * m20 * m12 + 2.0f * r3 * m12 * m22
                     + r6 * m21 * m12 + r5 * m10 * m22 + r6 * m11 * m22 + r4 * m20 * m11 + 2.0f * r2 * m11 * m21;
        Data[7][i] = r9 * m02 + r8 * m01 + r7 * m00;
        Data[8][i] = r7 * m10 + r9 * m12 + r8 * m11;
        Data[9][i] = r9 * m22 + r8 * m21 + r7 * m20;
    }
}

// The default lighting set, plus the light at pos if there is one.
void cIrradiance::SetDefaultLights(const t4Vector* pos)
{
    Clear();
    if (cIrradianceDataBase::TheDataBase.mNumItem > 0) {
        AddScaled(cIrradianceDataBase::TheDataBase.Get(cIrradianceDataBase::mDefaultId), kv4White, 1.0f);
    }
    if (pos) {
        AddSunTerm(pos, 1.0f);
    }
}

// Adds a sun term to the fourth components: a fixed lobe turned towards pos as seen from the camera, scaled by
// scale (DevvyDont: addSunTerm).
void cIrradiance::AddSunTerm(const t4Vector* pos, float scale)
{
    cIrradiance lobe;
    lobe.Data[0][3] = 0.495416f;
    lobe.Data[1][3] = 0.0f;
    lobe.Data[2][3] = -0.0f;
    lobe.Data[3][3] = -1.48625f;
    lobe.Data[4][3] = 0.0f;
    lobe.Data[5][3] = 0.0f;
    lobe.Data[6][3] = 0.0f;
    lobe.Data[7][3] = 0.20466559f;
    lobe.Data[8][3] = 0.0f;
    lobe.Data[9][3] = 0.0f;
    t4Matrix view = GrMan->GetView();
    t4Vector eye = -view.getOffset();
    view.transpose();
    eye = view * eye;
    eye.w = 1.0f;
    t4Vector dir = !(*pos - eye);
    float z = dir.z;
    dir.z = 0.0f;
    float length = ~dir;
    float elevation = -EA::Math::fATan(z / length);
    float azimuth;
    if (0.0f < length) {
        float norms = EA::Math::fSqrt((dir * dir) * (t4Vector::XAxis * t4Vector::XAxis));
        if (norms < 0.001f) {
            azimuth = 0.0f;
        } else {
            azimuth = EA::Math::fACos(bracket(-1.0f, (dir * t4Vector::XAxis) / norms, 1.0f));
        }
        if (dir.y < 0.0f) {
            azimuth = 6.2831855f - azimuth;
        }
    } else {
        azimuth = 0.0f;
    }
    t4Matrix frame = t4Matrix::Identity;
    frame.translate(eye);
    frame.preRotate(t4Vector::YAxis, -elevation);
    frame.preRotate(t4Vector::ZAxis, -azimuth);
    frame.transpose();
    static t4Matrix axisSwap(0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             1.0f);
    t4Matrix basis = frame * axisSwap;
    t3Matrix rotation = basis.as3Matrix();
    lobe.Rotate(rotation, 3, 3);
    AddScaledSun(lobe, scale * cfm_sav::Render_Irradiance_kRimScale);
}

// Also gives how much the light faces pos (minus the cosine with its direction).
bool getSpotLightDir(const t3Vector& pos, t4Vector& dir, const tLightRecord* light, float* dist, float* invDist,
                   float* facing)
{
    float len, inv;
    float dx = light->m_fvWorldPos.x - pos.x;
    float dy = light->m_fvWorldPos.y - pos.y;
    float dz = light->m_fvWorldPos.z - pos.z;
    float distSq = dx * dx + dy * dy + dz * dz;
    if (light->m_fMaxDistance * light->m_fMaxDistance < distSq) {
        return false;
    }
    if (distSq != 0.0f) {
        len = EA::Math::fSqrt(distSq);
        inv = 1.0f / len;
    } else {
        inv = 1.0f;
        len = inv;
    }
    dx *= inv;
    dy *= inv;
    dz *= inv;
    *facing = -(dx * light->m_fvDirection.x + dy * light->m_fvDirection.y + dz * light->m_fvDirection.z);
    *dist = len;
    *invDist = inv;
    dir.x = dx;
    dir.y = dy;
    dir.z = dz;
    dir.w = 1.0f;
    return true;
}

bool getPointLightDir(const t3Vector& pos, t4Vector& dir, const tLightRecord* light, float* dist, float* invDist)
{
    float dx = light->m_fvWorldPos.x - pos.x;
    float dy = light->m_fvWorldPos.y - pos.y;
    float radius = light->m_fMaxDistance;
    float dz = light->m_fvWorldPos.z - pos.z;
    float distSq = dx * dx + dy * dy + dz * dz;
    if (radius * radius < distSq) {
        return false;
    }
    float len = EA::Math::fSqrt(distSq);
    *dist = len;
    float inv = 1.0f / len;
    *invDist = inv;
    dy *= inv;
    dz *= inv;
    dx *= inv;
    dir.w = 1.0f;
    dir.x = dx;
    dir.y = dy;
    dir.z = dz;
    return true;
}

// Adds a spot or point light as seen from position: its falloff (cWorldLightMan::GetIntensity's, without the RGB
// intensity) clamped to [0, 5] scales the light's colour, added from the light's direction.
void cIrradiance::AddLight(const t4Vector& position, const tLightRecord* light)
{
    t4Vector dir;
    float intensity;
    float distanceScale;
    float cosAngle;
    float invDistance;
    float distance;
    switch (light->m_eLightType) {
    case eNEWLight_Directional:
        break;
    case eNEWLight_Spot:
        if (getSpotLightDir(reinterpret_cast<const t3Vector&>(position), dir, light, &distance, &invDistance, &cosAngle)) {
            if (cosAngle >= light->Unknown60) {
                distanceScale = cGraphicsMan::adjustDistanceIntensity(light->m_fMaxDistance, distance);
                intensity = cGraphicsMan::getIntensityInv(invDistance, light->m_cDecayRate) *
                                  light->m_fIntensity * distanceScale;
                if (cosAngle >= light->Unknown5C) {
                    intensity *= cGraphicsMan::calcLightPowf(cosAngle, light->m_cDropOff);
                } else {
                    intensity *= cGraphicsMan::calcLightPowf(light->Unknown5C, light->m_cDropOff);
                    intensity *= (cosAngle - light->Unknown60) / (light->Unknown5C - light->Unknown60);
                }
                intensity = bracket(0.0f, intensity, 5.0f);
                AddDirectional(dir, light->m_fvColor * intensity);
            }
        }
        break;
    case eNEWLight_Point:
        if (getPointLightDir(reinterpret_cast<const t3Vector&>(position), dir, light, &distance, &invDistance)) {
            float scale = cGraphicsMan::adjustDistanceIntensity(light->m_fMaxDistance, distance);
            float amount = cGraphicsMan::getIntensityInv(invDistance, light->m_cDecayRate);
            intensity = amount * light->m_fIntensity * scale;
            intensity = bracket(0.0f, intensity, 5.0f);
            AddDirectional(dir, light->m_fvColor * intensity);
        }
        break;
    case eNEWLight_Ambient:
        break;
    }
}

cIrradiance& cIrradianceDataBase::Get(int id)
{
    if (id >= mNumItem) {
        id = mNumItem - 1;
    }
    return mIrradianceArray[id];
}

cIrradiance& cIrradianceDataBase::Get(const char* name)
{
    return Get(GetIDByName(name));
}

// Names are 8 bytes each; an unknown name gives the first set.
int cIrradianceDataBase::GetIDByName(const char* name)
{
    for (int i = 0; i < mNumItem; i++) {
        if (strcmp(name, &mIrradianceNames[i * 8]) == 0) {
            return i;
        }
    }
    return 0;
}

// The file holds the count, then the names (8 bytes each), then the lighting sets.
void cIrradianceDataBase::Load()
{
    mData = FILE_load("data/worlds/irr.dat", 0x100);
    char* data = mData + sizeof(int);
    mNumItem = *reinterpret_cast<int*>(mData);
    int namesSize = mNumItem * 8;
    int arraySize = mNumItem * sizeof(cIrradiance);
    mIrradianceNames = new char[namesSize];
    char* sets = data + namesSize;
    mIrradianceArray = reinterpret_cast<cIrradiance*>(new char[arraySize]);
    memcpy(mIrradianceNames, data, namesSize);
    memcpy(mIrradianceArray, sets, arraySize);
    delete[] mData;
}

void cIrradianceDataBase::Purge()
{
    if (mNumItem != 0) {
        delete[] mIrradianceNames;
        delete[] reinterpret_cast<char*>(mIrradianceArray);
        mIrradianceNames = 0;
        mIrradianceArray = 0;
        mNumItem = 0;
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cIrradianceDataBase::mDefaultId = 0;

} // namespace ssx::online::ssx3::game
