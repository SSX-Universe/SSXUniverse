// Copied from SSX 3 (the decomp's src/render/playerlights.cpp).
#include "common.h"
#include "render/playerlights.h"

namespace ssx::online::ssx3::game {
void cPlayerLights::Clear()
{
    mNumDirectionalLights = 0;
    mExtraAmbientLight = tRGB(0.0f, 0.0f, 0.0f);
    mPlayerIsAdditive = false;
    mBoardIsAdditive = false;
}

void cPlayerLights::AddAmbient(const tRGB& colour)
{
    mExtraAmbientLight.R += colour.R;
    mExtraAmbientLight.G += colour.G;
    mExtraAmbientLight.B += colour.B;
}

void cPlayerLights::AddDirectional(const t4Vector& direction, const tRGB& colour)
{
    if (mNumDirectionalLights >= 5) {
        return; // ONLINE: as many as there is room for
    }
    mDirectionalLightColours[mNumDirectionalLights] = colour;
    mDirectionalLightDirections[mNumDirectionalLights] = direction;
    mNumDirectionalLights++;
}

void cPlayerLights::PlayerIsAdditive(bool additive)
{
    mPlayerIsAdditive = additive;
}

void cPlayerLights::BoardIsAdditive(bool value)
{
    mBoardIsAdditive = value;
}

} // namespace ssx::online::ssx3::game
