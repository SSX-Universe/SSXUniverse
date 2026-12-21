// Copied from SSX 3 (the decomp's src/visualfx/crowdrender2d.h).
#ifndef CROWDRENDER2D_H
#define CROWDRENDER2D_H

#include "common.h"
#include "shape.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// How a 2D crowd animation steps through its frames (PSP names).
enum eAnimPlayType {
    kAT_Fwd = 0,
    kAT_Bck = 1,
    kAT_CycF = 2,
    kAT_CycB = 3,
    kAT_CycLoop = 4,
};

// The 0x20-byte object initCrowdAnim builds (DevvyDont calls it cCrowdAnim2D; no PSP counterpart). The field
// meanings are not known yet.
struct cCrowdAnim2D {
    /* 0x00 */ int m_TargetState;
    /* 0x04 */ int m_CurrentAnimation;
    /* 0x08 */ int m_CurrentPlayType; // 4 when built
    /* 0x0C */ int m_iCurrentFrame;
    /* 0x10 */ int m_iCurrentFrameTexID; // copied from the first texture set's iTexID[0]
    /* 0x14 */ int m_iUpdateTick; // 3 when built
    /* 0x18 */ int m_iLastTick; // TheAppMan->Tick when built
    /* 0x1C */ void* Data;
};

// What the 2D crowd renderer keeps (name unknown); loadCrowdTextures fills it. Size 0x10.
struct cCrowdRender2D {
    cCrowdRender2D();  // loads the textures
    ~cCrowdRender2D(); // purges them
    /* 0x0 */ char* m_pShpFile; // the loaded shape file
    /* 0x4 */ int m_iWidth;   // width of the first shape
    /* 0x8 */ int m_iHeight;   // height of the first shape
    /* 0xC */ int m_uiType; // the first byte of the shape's header
};

// One set of crowd textures (name unknown). Size 0xD8.
struct tCrowdAnim {
    /* 0x00 */ int animID;
    /* 0x04 */ int iNumFrame;          // number of shapes in the set
    /* 0x08 */ char sFrames[16][5];  // their names in the shape file
    /* 0x58 */ SHAPE* pShpFrames[16];   // the located shapes
    /* 0x98 */ int iTexID[16];      // their texture IDs in the graphics manager
};

// The texture sets in .data (one).
extern tCrowdAnim gCrowdTexSets[1];
// The shape file's name.
extern const char D_004875C0[];

// 2D crowd rendering. These functions have no PSP counterpart and keep func_ names until the class is known
// (see docs/unnamed_symbols.md).
void loadCrowdTextures(cCrowdRender2D* crowd); // descriptive name
void purgeCrowdTextures(cCrowdRender2D* crowd); // descriptive name
void* newCrowdAnim(void* data); // descriptive name
void updateCrowdAnim(void* anim); // advances a crowd animation
void* initCrowdAnim(void* memory, void* data); // descriptive name
int nextAnimFrame(void* object, int frame, int numFrames, eAnimPlayType* playType); // descriptive name

extern const char D_004875D8[];

} // namespace ssx::online::ssx3::game

#endif /* CROWDRENDER2D_H */
