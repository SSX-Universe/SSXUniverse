// Copied from SSX 3 (the decomp's src/render/playerlights.h).
#ifndef RENDER_PLAYERLIGHTS_H
#define RENDER_PLAYERLIGHTS_H

#include "common.h"
#include "argb.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// The lights that only affect one rider. Size 0xB0; names from the PSP debug info (its bools are 1 byte).
class cPlayerLights {
public:
    void Clear();
    void AddAmbient(const tRGB& colour);
    void AddDirectional(const t4Vector& direction, const tRGB& colour);
    void PlayerIsAdditive(bool additive);
    void BoardIsAdditive(bool value);

    /* 0x00 */ tRGB mExtraAmbientLight;
    /* 0x0C */ int mNumDirectionalLights = 0;
    /* 0x10 */ tRGB mDirectionalLightColours[5];
    /* 0x50 */ t4Vector mDirectionalLightDirections[5];
    /* 0xA0 */ bool mPlayerIsAdditive = false;
    /* 0xA4 */ bool mBoardIsAdditive = false;
    /* 0xA8 */ char UnknownA8[0x8];
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_PLAYERLIGHTS_H */
