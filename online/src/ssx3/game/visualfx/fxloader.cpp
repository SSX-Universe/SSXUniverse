// Copied from SSX 3 (the decomp's src/visualfx/fxloader.cpp).
#include "common.h"
#include "shape.h"
#include "visualfx/fxloader.h"
#include "render/graphicsman.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// Loads the effect textures from the particle shapes and, unless particlesOnly, the effect shapes.
cFXLoader::cFXLoader(bool particlesOnly)
{
    char* files[2];
    int textureId;
    SHAPE* shape;
    int numFiles = particlesOnly ? 1 : 2;
    for (int i = 0; i < numFiles; i++) {
        switch (i) {
        case 0:
            files[i] = FILE_load("data/textures/particle.ssh", 0x100);
            break;
        case 1:
            files[i] = FILE_load("data/textures/effects.ssh", 0x100);
            break;
        }
    }
    cGraphicsMan* graphicsMan = GrMan;
    for (int effect = 0; effect < 81; effect++) {
        shape = 0;
        for (int i = 0; i < numFiles; i++) {
            shape = SHAPE_locatez(files[i], gFXShape[effect].Name);
            if (shape) {
                break;
            }
        }
        textureId = -1;
        if (shape) {
            textureId = GrMan->AddTexture(shape, gFXShape[effect].Name, gFXShape[effect].LockType, true, -1);
        }
        graphicsMan->setEffectTexMap(effect, textureId);
    }
    for (int i = 0; i < numFiles; i++) {
        MEM_free(files[i]);
    }
    for (int i = 0; i < 10; i++) {
        graphicsMan->mCharSpecTexID[i] = graphicsMan->getEffectTexMap(71 + i);
    }
}

// Removes the effect textures that were loaded.
cFXLoader::~cFXLoader()
{
    cGraphicsMan* graphicsMan = GrMan;
    for (int i = 0; i < 81; i++) {
        if (graphicsMan->getEffectTexMap(i) != -1) {
            graphicsMan->RemoveTexture(graphicsMan->getEffectTexMap(i));
            graphicsMan->setEffectTexMap(i, -1);
        }
    }
}

} // namespace ssx::online::ssx3::game
