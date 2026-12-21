// Copied from SSX 3 (the decomp's src/visualfx/crowdrender2d.cpp).
#include "visualfx/crowdrender2d.h"
#include <common.h>
#include "outside.h"
#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

// The functions in this file have no PSP counterpart, so they keep func_ names (DevvyDont calls them
// cCrowdRender2D/cCrowdAnim2D methods; see docs/unnamed_symbols.md). They take the object as a plain pointer
// until the class is known.

// The one texture set: 16 shape names, the located shapes (zero) and texture IDs (-1) filled in by loadCrowdTextures.
tCrowdAnim gCrowdTexSets[1] = {{0, 16, {"an00", "an01", "an02", "an03", "an04", "an05", "an06", "an07", "an08", "an09", "an10", "an11", "an12", "an13", "an14", "an15"}, {0}, {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}}};
// One step of a crowd animation's state change (no source name).
struct tCrowdAnimStep {
    int Set;      // the texture set to change to
    int PlayType; // how to play it
    int When;     // 0: at the first frame, 1: at the last frame, 2: at once
};
tCrowdAnimStep gCrowdAnimSteps[1] = {{0, 4, 3}}; // the next 4 bytes are alignment padding
int gCrowdStateFirstStep[4] = {0}; // each state's first step

cCrowdRender2D::cCrowdRender2D()
{
    loadCrowdTextures(this);
}

cCrowdRender2D::~cCrowdRender2D()
{
    purgeCrowdTextures(this);
}

// Loads the shape file and adds a texture for every shape of every set.
void loadCrowdTextures(cCrowdRender2D* crowd)
{
    crowd->m_pShpFile = FILE_load(D_004875C0, 0x5000000);
    for (int i = 0; i < 1; i++) {
        for (int j = 0; j < gCrowdTexSets[i].iNumFrame; j++) {
            gCrowdTexSets[i].pShpFrames[j] = SHAPE_locate(crowd->m_pShpFile, gCrowdTexSets[i].sFrames[j]);
            gCrowdTexSets[i].iTexID[j] = GrMan->AddTexture(
                gCrowdTexSets[i].pShpFrames[j], gCrowdTexSets[i].sFrames[j], GM_TEXTYPE_DYNAMIC, false, -1);
        }
    }
    SHAPE* shape = gCrowdTexSets[0].pShpFrames[0];
    crowd->m_iWidth = shape->width;
    crowd->m_iHeight = shape->height;
    crowd->m_uiType = *reinterpret_cast<unsigned char*>(shape);
}

void purgeCrowdTextures(cCrowdRender2D* crowd)
{
    for (int i = 0; i < 1; i++) {
        for (int j = 0; j < gCrowdTexSets[i].iNumFrame; j++) {
            GrMan->RemoveTexture(gCrowdTexSets[i].iTexID[j]);
        }
    }
    MEM_free(crowd->m_pShpFile);
}

// Allocates a 0x20-byte object and constructs it from data. The class is not known yet, so the new expression
// is written as its operator new call followed by the constructor, initCrowdAnim.
void* newCrowdAnim(void* data)
{
    // PORT: the object's native size (its Data pointer is 8 bytes, so it's bigger than retail's 0x20).
    void* memory = operator new(sizeof(cCrowdAnim2D));
    return initCrowdAnim(memory, data);
}

// Constructs the 0x20-byte crowd animation object in memory (see cCrowdAnim2D).
void* initCrowdAnim(void* memory, void* data)
{
    cCrowdAnim2D* anim = static_cast<cCrowdAnim2D*>(memory);
    anim->Data = data;
    anim->m_CurrentPlayType = kAT_CycLoop;
    anim->m_CurrentAnimation = 0;
    anim->m_iCurrentFrame = 0;
    anim->m_iCurrentFrameTexID = gCrowdTexSets[0].iTexID[0];
    anim->m_TargetState = 0;
    anim->m_iLastTick = cAppMan::TheAppMan->Tick;
    anim->m_iUpdateTick = 3;
    return memory;
}

// The next frame of a crowd animation. The two ping-pong types turn into each other at either end.
// object is the cCrowdAnim2D; it isn't used.
int nextAnimFrame(void* object, int frame, int numFrames, eAnimPlayType* playType)
{
    switch (*playType) {
    case kAT_Fwd:
        frame++;
        if (frame >= numFrames) {
            frame = numFrames - 1;
        }
        break;
    case kAT_Bck:
        frame--;
        if (frame < 0) {
            frame = 0;
        }
        break;
    case kAT_CycF:
        if (numFrames != 1) {
            frame++;
            if (frame >= numFrames) {
                frame = numFrames - 2;
                *playType = kAT_CycB;
            }
        }
        break;
    case kAT_CycB:
        if (numFrames != 1) {
            frame--;
            if (frame < 0) {
                frame = 1;
                *playType = kAT_CycF;
            }
        }
        break;
    case kAT_CycLoop:
        if (numFrames != 1) {
            frame++;
            if (frame >= numFrames) {
                frame = 0;
            }
        }
        break;
    }
    return frame;
}

// Advances a crowd animation: after its interval, steps the frame, changing to the state's texture set when
// the step allows it.
void updateCrowdAnim(void* object)
{
    cCrowdAnim2D* anim = static_cast<cCrowdAnim2D*>(object);
    int tick = cAppMan::TheAppMan->Tick;
    if (tick - anim->m_iLastTick < anim->m_iUpdateTick) {
        return;
    }
    anim->m_iLastTick = tick;
    tCrowdAnimStep* row = &gCrowdAnimSteps[gCrowdStateFirstStep[anim->m_TargetState]];
    // Retail adds the offset first, as integer arithmetic does.
    tCrowdAnimStep* step = ps2_ptr_cast<tCrowdAnimStep*>(
        anim->m_CurrentAnimation * sizeof(tCrowdAnimStep) + ps2_ptr_cast<unsigned int>(row));
    if (step->Set == anim->m_CurrentAnimation) {
        anim->m_iCurrentFrame = nextAnimFrame(anim, anim->m_iCurrentFrame, gCrowdTexSets[step->Set].iNumFrame,
                                        reinterpret_cast<eAnimPlayType*>(&anim->m_CurrentPlayType));
    } else {
        switch (step->When) {
        case 0:
            if (anim->m_CurrentPlayType == kAT_Fwd) {
                anim->m_CurrentPlayType = kAT_Bck;
            }
            if (anim->m_iCurrentFrame == 0) {
                anim->m_CurrentAnimation = step->Set;
                anim->m_CurrentPlayType = step->PlayType;
                if (anim->m_CurrentPlayType == kAT_Bck) {
                    anim->m_iCurrentFrame = gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame - 1;
                } else {
                    anim->m_iCurrentFrame = 0;
                }
            } else {
                anim->m_iCurrentFrame = nextAnimFrame(anim, anim->m_iCurrentFrame, gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame,
                                                reinterpret_cast<eAnimPlayType*>(&anim->m_CurrentPlayType));
            }
            break;
        case 1:
            if (anim->m_CurrentPlayType == kAT_Bck) {
                anim->m_CurrentPlayType = kAT_Fwd;
            }
            if (anim->m_iCurrentFrame == gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame - 1) {
                anim->m_CurrentAnimation = step->Set;
                anim->m_CurrentPlayType = step->PlayType;
                if (anim->m_CurrentPlayType == kAT_Bck) {
                    anim->m_iCurrentFrame = gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame - 1;
                } else {
                    anim->m_iCurrentFrame = 0;
                }
            } else {
                anim->m_iCurrentFrame = nextAnimFrame(anim, anim->m_iCurrentFrame, gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame,
                                                reinterpret_cast<eAnimPlayType*>(&anim->m_CurrentPlayType));
            }
            break;
        case 2:
            anim->m_CurrentAnimation = step->Set;
            anim->m_CurrentPlayType = step->PlayType;
            anim->m_iCurrentFrame = nextAnimFrame(anim, anim->m_iCurrentFrame, gCrowdTexSets[anim->m_CurrentAnimation].iNumFrame,
                                            reinterpret_cast<eAnimPlayType*>(&anim->m_CurrentPlayType));
            break;
        }
    }
    anim->m_iCurrentFrameTexID = gCrowdTexSets[anim->m_CurrentAnimation].iTexID[anim->m_iCurrentFrame];
}

} // namespace ssx::online::ssx3::game
