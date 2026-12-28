// Copied from SSX 3 (the decomp's src/object/flagnode.h).
#ifndef OBJECT_FLAGNODE_H
#define OBJECT_FLAGNODE_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"
#include "object/objnode.h"
#include "object/instancenode.h"
#include "wscript/wscriptnulltype.h"
#include "vector.h"
#include "argb.h"
#include "wscript/wscriptman.h"
#include "render/garbageman.h"
#include <deque>
#include <vector>

namespace ssx::online::ssx3::game {

struct tInstanceRecord;
struct tMaterialBlockRecord;

// The debug switches for flags. Only what decompiled code uses is declared.
class cFlags : public cVisualEffect {
public:
    static int& EnableRender() { return m_EnableRender; }
    static int EnableUpdate() { return m_EnableUpdate; }
    static int m_EnableUpdate;
    static int m_EnableRender;
};

// A grid of vertices drawn by the graphics manager (PSP size 0x8). Vtable pointer at 0x4; the virtual order is
// the PSP build's.
class cGridMesh : public cGarbageMan {
public:
    virtual ~cGridMesh();
    virtual bool IsOk();
    virtual void Update(t3Vector* verts);
    // Slots 3 and 4 are two more of the PSP Update overloads (PS2 signatures from cPS2GridMesh's).
    virtual void Update(t2Vector* uvs);
    virtual void Update(t3Vector* verts, tARGB* colours);
    virtual void Update(t3Vector* verts, tARGB* colours, t2Vector* uvs);
    // Slot 6 draws with the first material of a block; slot 7 with a texture (both PSP Render, unknown signatures).
    virtual void Render(const t4Matrix* instanceMatrix, const tMaterialBlockRecord* materials, t4Matrix* textureMatrix);
    virtual void Render(const t4Matrix* instanceMatrix, int texture, t4Matrix* textureMatrix);
    virtual void SetScale(float scale); // PSP name; empty in retail (slot 8)
};

// What a script asks for to make a flag (PSP layout).
// MakeFlagFunc's arguments (PSP layout). Size 0x6C.
struct tMakeFlagData {
    tMakeFlagData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMakeFlagData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        BaseSideHeld = 1;
        OppositeSideHeld = 0;
        PerpSideHeld = 0;
        Speed1 = 1.0f;
        Magnitude1 = 25.0f;
        Frequency1 = 1.0f;
        Speed2 = 1.0f;
        Magnitude2 = unknownDefaultFloat(0.0f);
        Frequency2 = 1.0f;
        Speed3 = 1.0f;
        Magnitude3 = unknownDefaultFloat(0.0f);
        Frequency3 = 1.0f;
        Speed4 = 1.0f;
        Magnitude4 = unknownDefaultFloat(0.0f);
        Frequency4 = 1.0f;
        LowWindX = unknownDefaultFloat(0.0f);
        LowWindY = unknownDefaultFloat(0.0f);
        LowWindZ = unknownDefaultFloat(0.0f);
        HighWindX = unknownDefaultFloat(0.0f);
        HighWindY = unknownDefaultFloat(0.0f);
        HighWindZ = unknownDefaultFloat(0.0f);
        MinWindFactor = unknownDefaultFloat(0.0f);
        UScroll = unknownDefaultFloat(0.0f);
        VScroll = unknownDefaultFloat(0.0f);
        OverSaturate = 0;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int BaseSideHeld;
    /* 0x08 */ int OppositeSideHeld;
    /* 0x0C */ int PerpSideHeld;
    /* 0x10 */ float Speed1;
    /* 0x14 */ float Magnitude1;
    /* 0x18 */ float Frequency1;
    /* 0x1C */ float Speed2;
    /* 0x20 */ float Magnitude2;
    /* 0x24 */ float Frequency2;
    /* 0x28 */ float Speed3;
    /* 0x2C */ float Magnitude3;
    /* 0x30 */ float Frequency3;
    /* 0x34 */ float Speed4;
    /* 0x38 */ float Magnitude4;
    /* 0x3C */ float Frequency4;
    /* 0x40 */ float LowWindX;
    /* 0x44 */ float LowWindY;
    /* 0x48 */ float LowWindZ;
    /* 0x4C */ float HighWindX;
    /* 0x50 */ float HighWindY;
    /* 0x54 */ float HighWindZ;
    /* 0x58 */ float MinWindFactor;
    /* 0x5C */ float UScroll;
    /* 0x60 */ float VScroll;
    /* 0x64 */ int OverSaturate;
    /* 0x68 */ WScriptNullType Null;
};

// How a kind of flag moves (PSP layout). Size 0x58.
struct tFlagState {
    /* 0x00 */ char mBaseSideHeld;
    /* 0x01 */ char mOppositeSideHeld;
    /* 0x02 */ char mPerpSideHeld;
    /* 0x03 */ char mOverSaturate;
    /* 0x04 */ float mSpeed[4];
    /* 0x14 */ float mMagnitude[4];
    /* 0x24 */ float mFrequency[4];
    /* 0x34 */ t3Vector mLowWindMovement;
    /* 0x40 */ t3Vector mHighWindMovement;
    /* 0x4C */ float mMinWindFactor;
    /* 0x50 */ float mUScrollRate;
    /* 0x54 */ float mVScrollRate;

    tFlagState() {}
    tFlagState(tMakeFlagData* data);
};

// What identifies a set's kind of flag and how many flags it holds. Size 0x60.
struct tFlagSetState {
    tFlagSetState();

    /* 0x00 */ tFlagState mFlagData;
    /* 0x58 */ tResourceID mModelID;
    /* 0x5C */ int mCurrentNumInstances;
};

// One set of flags of the same kind. Size 0x188. Only the members used by decompiled code are declared.
class cFlagSet : public tFlagSetState {
public:
    cFlagSet();
    void update();
    void updateGrid(t3Vector* verts);
    void render();
    void CreateMesh(tInstanceRecord* instance);
    bool Empty() { return mCurrentNumInstances == 0; }
    bool RemoveFlag(tInstanceRecord* instance);
    void PurgeMesh();

    bool SameKind(tFlagState* state, tInstanceRecord* instance);
    void AddFlag(tFlagState* state, tInstanceRecord* instance);

    // The sets take turns updating their grids, over two frames.
    static int mgFrameToUpdateGridCounter;

    /* 0x60 */ cGridMesh* mGridMesh;
    /* 0x64 */ int mFlagVertsHorizontal;
    /* 0x68 */ int mFlagVertsVertical;
    /* 0x6C */ float mfFlagVertsHorizontalMinusOne;
    /* 0x70 */ float mfFlagVertsVerticalMinusOne;
    /* 0x74 */ t3Vector* mVerts;
    /* 0x78 */ float mFlagTime[4];
    /* 0x88 */ float mScrollU;
    /* 0x8C */ float mScrollV;
    /* 0x90 */ int mFrameToUpdateGrid;
    /* 0x94 */ std::vector<tInstanceRecord*> mInstances; // ONLINE: as many as there are; retail's 60 were written past
    // vtable pointer at 0x184
    virtual ~cFlagSet();
};

// The node of a flag instance. Retail vtable 0x48FC10.
class cFlagNode : public cInstanceNode {
public:
    cFlagNode(const int id, tInstanceRecord* instance, tMakeFlagData* data);
    virtual ~cFlagNode();
    virtual void render();
};

// Keeps all the flags of the world. Only the members used by decompiled code are declared.
class cFlagManager : public cObjNode {
public:
    cFlagManager(int id);
    ~cFlagManager();
    virtual void render();
    void update();
    void AddFlag(tInstanceRecord* instance, tFlagState* state);
    void RemoveFlag(tInstanceRecord* instance);
    float GetWindFactor() { return mCurrentWindFactor; } // July 17 .gnu.linkonce.t name

    /* 0x10 */ float mCurrentWindFactor;
    /* 0x14 */ float mWindBase;
    /* 0x18 */ float mWindDelta;
    /* 0x1C */ float mWindTime;
    /* 0x20 */ std::deque<cFlagSet> mFlagSets = std::deque<cFlagSet>(15); // ONLINE: as many kinds as are loaded
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_FLAGNODE_H */
