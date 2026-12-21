// Copied from SSX 3 (the decomp's src/render/irradiance.h).
#ifndef RENDER_IRRADIANCE_H
#define RENDER_IRRADIANCE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tLightRecord;

// One lighting set. Size 0xA0 on the PS2: ten four-float rows (the PS2 functions work on all ten, VU0 a row
// at a time). The PSP build's 0x44-byte layout (a name, an ambient colour and two lights) doesn't apply.
class cIrradiance {
public:
    void Clear(); // PSP name: zeroes every row
    // Unnamed; see docs/unnamed_symbols.md.
    void SetCoefficients(const float* values); // fills the rows from a table, 3 floats apart
    // Adds a light of colour from (x, y, z), weighted by scale, to every row (spherical harmonics).
    void AddDirectional(float scale, float x, float y, float z, const t3Vector& colour); // descriptive name
    void AddDirectional(const t4Vector& dir, const t3Vector& colour); // AddDirectional at full strength
    void AddAmbient(const t3Vector& colour); // adds to the first row
    void AddScaled(const cIrradiance& other, const t4Vector& colour, float scale); // descriptive name
    void AddScaledSun(const cIrradiance& other, float scale); // adds other's fourth components
    void Tint(const t4Vector& colour); // descriptive name
    void Scale(const t4Vector& colour, float scale);
    void AddLight(const t4Vector& position, const tLightRecord* light); // adds one light (not decompiled yet)
    void SetDefaultLights(const t4Vector* pos);
    // Unnamed: rotates the spherical harmonics of channels first to last by rotation (AddSunTerm: 3, 3).
    void Rotate(const t3Matrix& rotation, int first, int last);
    void AddSunTerm(const t4Vector* pos, float scale); // adds a sun term towards pos
    cIrradiance& operator*(float scale); // PSP name: scales every row in place

    static const t4Vector kv4White; // PSP name

    // The rows as vectors (the storage is plain floats: a local cIrradiance runs no constructor loop).
    t4Vector& Row(int i) { return *reinterpret_cast<t4Vector*>(Data[i]); }
    const t4Vector& Row(int i) const { return *reinterpret_cast<const t4Vector*>(Data[i]); }

    /* 0x00 */ alignas(16) float Data[10][4];
};

cIrradiance operator+(const cIrradiance& a, const cIrradiance& b); // PSP name
cIrradiance operator*(const cIrradiance& irradiance, float scale); // PSP name

// The loaded lighting sets, looked up by name. Size 0x10 (PSP names).
class cIrradianceDataBase {
public:
    // PSP DWARF: an inline constructor; the render statics' initialiser clears both words.
    cIrradianceDataBase()
    {
        mNumItem = 0;
        mData = 0;
    }
    void Load();
    void Purge(); // PSP name
    int GetIDByName(const char* name);
    cIrradiance& Get(int id);
    cIrradiance& Get(const char* name); // Get(GetIDByName(name))
    cIrradiance& Get() { return Get(mDefaultId); }
    static cIrradianceDataBase& GetTheDataBase() { return TheDataBase; }
    void SetDefaultIDByName(const char* name) { mDefaultId = GetIDByName(name); }

    /* 0x0 */ char* mData;
    /* 0x4 */ int mNumItem;
    /* 0x8 */ cIrradiance* mIrradianceArray;
    /* 0xC */ char* mIrradianceNames;

    static int mDefaultId;
    static cIrradianceDataBase TheDataBase;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_IRRADIANCE_H */
