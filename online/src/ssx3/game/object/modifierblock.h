// Copied from SSX 3 (the decomp's src/object/modifierblock.h).
#ifndef OBJECT_MODIFIERBLOCK_H
#define OBJECT_MODIFIERBLOCK_H

#include "common.h"
#include "object/transformmodifier.h"
#include "object/effectmodifier.h"
#include "object/railmodifier.h"
#include "object/physicsmodifier.h"
#include "world/chunkresolve.h"

namespace ssx::online::ssx3::game {

// Texture-scrolling and texture-flipping modifiers: no virtual functions or destructors in retail.
struct tAddTexFlipData;
struct tInstanceRecord;

// What a script asks for to scroll an object's texture (PSP layout; its last member is a null placeholder).
struct tAddUVScrollData {
    tAddUVScrollData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddUVScrollData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 5;
        UStart = unknownDefaultFloat(0.0f);
        VStart = unknownDefaultFloat(0.0f);
        UScroll = 0.0166667f;
        VScroll = 0.0166667f;
        TimeOn = 1.0f;
        TimeOff = unknownDefaultFloat(0.0f);
        AngVel = unknownDefaultFloat(0.0f);
        AxisX = unknownDefaultFloat(0.0f);
        AxisY = unknownDefaultFloat(0.0f);
        AxisZ = 1.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ float UStart;
    /* 0x0C */ float VStart;
    /* 0x10 */ float UScroll;
    /* 0x14 */ float VScroll;
    /* 0x18 */ float TimeOn;
    /* 0x1C */ float TimeOff;
    /* 0x20 */ float AngVel; // per second
    /* 0x24 */ float AxisX;
    /* 0x28 */ float AxisY;
    /* 0x2C */ float AxisZ;
    /* 0x30 */ WScriptNullType Null;
};

// The saved state of a texture scroll (PSP layout; the PS2 bool is 4 bytes). Size 0x50.
class cUVScrollModifierState {
public:
    /* 0x00 */ int Type;
    /* 0x04 */ float Time;
    /* 0x08 */ float TimeOn;
    /* 0x0C */ float TimeOff;
    /* 0x10 */ float Angle;
    /* 0x14 */ float AngVel; // per tick
    /* 0x20 */ t4Vector Axis;
    /* 0x30 */ t2Vector UV;
    /* 0x38 */ t2Vector UVScroll;
    /* 0x40 */ bool On;
};

// Scrolls an instance's texture coordinates. Size 0x50.
class cUVScrollModifier : public cUVScrollModifierState {
public:
    cUVScrollModifier(const tAddUVScrollData& data);
    // Builds the texture matrix in mat and returns it.
    const t4Matrix* getTextureMat(t4Matrix& mat) const;
    void update();
    void signal(int signal, float value);
};

// What a script asks for to flip an object's textures (PSP layout).
struct tAddTexFlipData {
    tAddTexFlipData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddTexFlipData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Type = 0;
        StartId = 0;
        Dir = 0;
        Speed = 2.0f;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ int Type;
    /* 0x08 */ int StartId; // a random first texture when negative
    /* 0x0C */ int Dir;
    /* 0x10 */ float Speed; // per second
    /* 0x14 */ WScriptNullType Null;
};

// The saved state of a texture flip (PSP layout). Size 0x18.
class cTexFlipModifierState {
public:
    /* 0x00 */ int Type;
    /* 0x04 */ float Time;
    /* 0x08 */ float Speed; // per tick
    /* 0x0C */ float BaseSpeed;
    /* 0x10 */ int Dir;
    /* 0x14 */ int TexIndex;
};

// Flips through an instance's textures. Size 0xE8; only the members used by decompiled code are declared.
class cTexFlipModifier : public cTexFlipModifierState {
public:
    cTexFlipModifier(const tAddTexFlipData& data, tInstanceRecord* instance);
    void update();
    void signal(int signal, float value);
    void setupTexFlip();
    void setTexIndex(int index);
    void setupMaterialRecords();
    int getNumTextures() { return NumTexFlipMaterials; }
    const tMaterialBlockRecord* getMaterialBlock() const
    {
        return reinterpret_cast<const tMaterialBlockRecord*>(&MaterialBlock);
    }

    /* 0x18 */ tInstanceRecord* Instance;
    /* 0x1C */ int NumMaterials;
    /* 0x20 */ int NumTexFlipMaterials;
    /* 0x24 */ tTexFlipMaterialBlockRecord MaterialBlock;
};

// The modifiers attached to a moving object. Names from the PSP build. Only the members used by decompiled
// code are declared.
struct tIntersectInfo;

// What a modifier block saves ahead of its modifiers (no source name). Size 0x34.
struct tModifierBlockReplay {
    /* 0x00 */ int Flags; // bit 0 transform, 1 UV scroll, 2 texture flip, 3 physics, 4 effects, 5 rails
    /* 0x04 */ int TransformType;
    /* 0x08 */ int PhysicsType;
    /* 0x0C */ int NumEffects;
    /* 0x10 */ int NumRails;
    /* 0x14 */ char EffectTypes[32];
};

struct tModifierBlock {
    tModifierBlock();
    ~tModifierBlock();
    void preUpdate();
    void render();
    cTransformModifier* getTransformModifier() { return RootTransform; }
    const tMaterialBlockRecord* getMaterialBlock() const { return TexFlip ? TexFlip->getMaterialBlock() : 0; }
    const t4Matrix* getTextureMat(t4Matrix& mat) const { return UVScroll ? UVScroll->getTextureMat(mat) : 0; }
    cMoveNode* getParent()
    {
        if (RootTransform != 0) {
            return RootTransform->getParent();
        }
        return 0;
    }
    void applyForce(const tIntersectInfo& info, const t4Vector& force);
    void postUpdate();
    void updateRootTransform();
    bool isComplete();
    void signal(int signal, float value);
    void clearComplete();
    void updateIntersectInfo(tIntersectInfo& info);
    void setBoundBox(const tBoundBox& boundbox);
    void setRadius(float radius);
    float getRadius() const;
    const tBoundBox* getBoundBox() const;
    bool isRootTransformDirty() const;
    void remTransformModifier();
    bool findRail(tResourceID splineId);
    void remRailModifier(tResourceID splineId);
    void remUVScrollModifier();
    void remTexFlipModifier();
    void remPhysicsModifier();
    void fadeEffectModifier();
    void transferEffectModifier(cEffectLink& effect);
    void remEffectModifier();
    void remHaloModifier();

    /* 0x00 */ cTransformModifier* RootTransform;
    /* 0x04 */ cUVScrollModifier* UVScroll;
    /* 0x08 */ cTexFlipModifier* TexFlip;
    /* 0x0C */ cPhysicsModifier* Physics;
    /* 0x10 */ cEffectLink Effect;
    /* 0x1C */ cRailLink Rail;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_MODIFIERBLOCK_H */
