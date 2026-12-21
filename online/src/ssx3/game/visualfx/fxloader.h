// Copied from SSX 3 (the decomp's src/visualfx/fxloader.h).
#ifndef VISUALFX_FXLOADER_H
#define VISUALFX_FXLOADER_H

#include "common.h"
#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

// Loads the textures of the visual effects.
class cFXLoader {
public:
    cFXLoader(bool particlesOnly);
    ~cFXLoader();
};

// An effect texture: its name in the shape files and how it's loaded (no source name). Size 0xC.
struct tFXShape {
    /* 0x0 */ char Name[8];
    /* 0x8 */ eGMTexLockType LockType;
};

// The effect shapes the loader looks up by name (July 17 fxloader.cpp assert: strlen(gFXShape[i].Name) == 4);
// defined with visualfx/boardtrailfx's data.
extern const tFXShape gFXShape[81];

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_FXLOADER_H */
