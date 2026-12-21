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

// visualfx/boardtrailfx.cpp
const tFXShape gFXShape[81] = {
    {"part", GM_TEXTYPE_DYNAMIC},
    {"ftr0", GM_TEXTYPE_DYNAMIC},
    {"ftr1", GM_TEXTYPE_DYNAMIC},
    {"ftr2", GM_TEXTYPE_DYNAMIC},
    {"fog0", GM_TEXTYPE_DYNAMIC},
    {"spry", GM_TEXTYPE_DYNAMIC},
    {"impt", GM_TEXTYPE_DYNAMIC},
    {"nois", GM_TEXTYPE_DYNAMIC},
    {"sfal", GM_TEXTYPE_DYNAMIC},
    {"ftr3", GM_TEXTYPE_DYNAMIC},
    {"ftr4", GM_TEXTYPE_DYNAMIC},
    {"spla", GM_TEXTYPE_DYNAMIC},
    {"ftr5", GM_TEXTYPE_DYNAMIC},
    {"star", GM_TEXTYPE_DYNAMIC},
    {"tmb1", GM_TEXTYPE_DYNAMIC},
    {"tmb2", GM_TEXTYPE_DYNAMIC},
    {"tmb3", GM_TEXTYPE_DYNAMIC},
    {"tmb4", GM_TEXTYPE_DYNAMIC},
    {"tmb5", GM_TEXTYPE_DYNAMIC},
    {"tmb6", GM_TEXTYPE_DYNAMIC},
    {"tmb7", GM_TEXTYPE_DYNAMIC},
    {"tmb8", GM_TEXTYPE_DYNAMIC},
    {"sprk", GM_TEXTYPE_DYNAMIC},
    {"exlm", GM_TEXTYPE_DYNAMIC},
    {"ospk", GM_TEXTYPE_DYNAMIC},
    {"brth", GM_TEXTYPE_DYNAMIC},
    {"spx0", GM_TEXTYPE_DYNAMIC},
    {"spx1", GM_TEXTYPE_DYNAMIC},
    {"spx2", GM_TEXTYPE_DYNAMIC},
    {"spx3", GM_TEXTYPE_DYNAMIC},
    {"spx4", GM_TEXTYPE_DYNAMIC},
    {"spx5", GM_TEXTYPE_DYNAMIC},
    {"spx6", GM_TEXTYPE_DYNAMIC},
    {"mnav", GM_TEXTYPE_DYNAMIC},
    {"ftr7", GM_TEXTYPE_DYNAMIC},
    {"ftr8", GM_TEXTYPE_DYNAMIC},
    {"ftr9", GM_TEXTYPE_DYNAMIC},
    {"blha", GM_TEXTYPE_DYNAMIC},
    {"bsha", GM_TEXTYPE_DYNAMIC},
    {"gcha", GM_TEXTYPE_DYNAMIC},
    {"orha", GM_TEXTYPE_DYNAMIC},
    {"rdha", GM_TEXTYPE_DYNAMIC},
    {"whha", GM_TEXTYPE_DYNAMIC},
    {"beam", GM_TEXTYPE_DYNAMIC},
    {"halo", GM_TEXTYPE_DYNAMIC},
    {"lens", GM_TEXTYPE_DYNAMIC},
    {"spec", GM_TEXTYPE_DYNAMIC},
    {"rim_", GM_TEXTYPE_DYNAMIC},
    {"glow", GM_TEXTYPE_DYNAMIC},
    {"pspc", GM_TEXTYPE_DYNAMIC},
    {"shad", GM_TEXTYPE_DYNAMIC},
    {"sun1", GM_TEXTYPE_DYNAMIC},
    {"sun2", GM_TEXTYPE_DYNAMIC},
    {"shal", GM_TEXTYPE_DYNAMIC},
    {"mhal", GM_TEXTYPE_DYNAMIC},
    {"btrl", GM_TEXTYPE_DYNAMIC},
    {"wake", GM_TEXTYPE_DYNAMIC},
    {"yrbn", GM_TEXTYPE_DYNAMIC},
    {"orbn", GM_TEXTYPE_DYNAMIC},
    {"rrbn", GM_TEXTYPE_DYNAMIC},
    {"brbn", GM_TEXTYPE_DYNAMIC},
    {"prbn", GM_TEXTYPE_DYNAMIC},
    {"psmr", GM_TEXTYPE_DYNAMIC},
    {"strm", GM_TEXTYPE_DYNAMIC},
    {"smal", GM_TEXTYPE_DYNAMIC},
    {"flsh", GM_TEXTYPE_DYNAMIC},
    {"ices", GM_TEXTYPE_DYNAMIC},
    {"icel", GM_TEXTYPE_DYNAMIC},
    {"gltr", GM_TEXTYPE_DYNAMIC},
    {"mist", GM_TEXTYPE_DYNAMIC},
    {"load", GM_TEXTYPE_DYNAMIC},
    {"env0", GM_TEXTYPE_DYNAMIC},
    {"env1", GM_TEXTYPE_DYNAMIC},
    {"env2", GM_TEXTYPE_DYNAMIC},
    {"env3", GM_TEXTYPE_DYNAMIC},
    {"env4", GM_TEXTYPE_DYNAMIC},
    {"env5", GM_TEXTYPE_DYNAMIC},
    {"env6", GM_TEXTYPE_DYNAMIC},
    {"env7", GM_TEXTYPE_DYNAMIC},
    {"env8", GM_TEXTYPE_DYNAMIC},
    {"env9", GM_TEXTYPE_DYNAMIC}
};

} // namespace ssx::online::ssx3::game
