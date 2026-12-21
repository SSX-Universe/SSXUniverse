// Copied from SSX 3 (the decomp's src/object/movenode.h).
#ifndef OBJECT_MOVENODE_H
#define OBJECT_MOVENODE_H

#include "common.h"
#include "object/instancenode.h"
#include "wscript/wscriptman.h"
#include "object/modifierblock.h"

namespace ssx::online::ssx3::game {

struct tModifierBlock;
struct tMaterialBlockRecord;

// A script's particle effect (AddParticleFunc and, as tMakeParticleData, MakeParticleFunc; PSP layout). Size 0xE0.
// It starts with the fields of tParticleData.
struct tAddParticleData {
    tAddParticleData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddParticleData(const WScriptNullType& null)
    {
        NumParticles = 1;
        NumBlur = 0;
        Duration = -1.0f;
        Damp = 1.0f;
        Size = 4.0f;
        Life = unknownDefaultFloat(0.0f);
        SizeR = unknownDefaultFloat(0.0f);
        LifeR = unknownDefaultFloat(0.0f);
        BlurStep = unknownDefaultFloat(0.0f);
        OffX = unknownDefaultFloat(0.0f);
        OffY = unknownDefaultFloat(0.0f);
        OffZ = unknownDefaultFloat(0.0f);
        R0X = unknownDefaultFloat(0.0f);
        R0Y = unknownDefaultFloat(0.0f);
        R0Z = unknownDefaultFloat(0.0f);
        R1X = unknownDefaultFloat(0.0f);
        R1Y = unknownDefaultFloat(0.0f);
        R1Z = unknownDefaultFloat(0.0f);
        VelX = unknownDefaultFloat(0.0f);
        VelY = unknownDefaultFloat(0.0f);
        VelZ = unknownDefaultFloat(0.0f);
        R0VX = unknownDefaultFloat(0.0f);
        R0VY = unknownDefaultFloat(0.0f);
        R0VZ = unknownDefaultFloat(0.0f);
        R1VX = unknownDefaultFloat(0.0f);
        R1VY = unknownDefaultFloat(0.0f);
        R1VZ = unknownDefaultFloat(0.0f);
        R2VX = unknownDefaultFloat(0.0f);
        R2VY = unknownDefaultFloat(0.0f);
        R2VZ = unknownDefaultFloat(0.0f);
        ForceX = unknownDefaultFloat(0.0f);
        ForceY = unknownDefaultFloat(0.0f);
        ForceZ = unknownDefaultFloat(0.0f);
        StartColA = 1.0f;
        StartColR = unknownDefaultFloat(0.0f);
        StartColG = unknownDefaultFloat(0.0f);
        StartColB = unknownDefaultFloat(0.0f);
        EndColA = 1.0f;
        EndColR = 1.0f;
        EndColG = 1.0f;
        EndColB = 1.0f;
        R0A = 1.0f;
        R0R = unknownDefaultFloat(0.0f);
        R0G = unknownDefaultFloat(0.0f);
        R0B = unknownDefaultFloat(0.0f);
        R1A = 1.0f;
        R1R = unknownDefaultFloat(0.0f);
        R1G = unknownDefaultFloat(0.0f);
        R1B = unknownDefaultFloat(0.0f);
        TextureId = 16;
        BlendMode = 0;
        SizeFinal = unknownDefaultFloat(0.0f);
        NumFlipTextures = 1;
        FlipTextureRate = 20.0f;
        InstId.m_ID = 0xFFFFFFFF;
        Null = null;
    }

    /* 0x00 */ int NumParticles;
    /* 0x04 */ int NumBlur;
    /* 0x08 */ float Duration; // negative plays forever
    /* 0x0C */ float Damp;
    /* 0x10 */ float Size;
    /* 0x14 */ float Life;
    /* 0x18 */ float SizeR;
    /* 0x1C */ float LifeR;
    /* 0x20 */ float BlurStep;
    /* 0x24 */ float OffX;
    /* 0x28 */ float OffY;
    /* 0x2C */ float OffZ;
    /* 0x30 */ float R0X;
    /* 0x34 */ float R0Y;
    /* 0x38 */ float R0Z;
    /* 0x3C */ float R1X;
    /* 0x40 */ float R1Y;
    /* 0x44 */ float R1Z;
    /* 0x48 */ float VelX;
    /* 0x4C */ float VelY;
    /* 0x50 */ float VelZ;
    /* 0x54 */ float R0VX;
    /* 0x58 */ float R0VY;
    /* 0x5C */ float R0VZ;
    /* 0x60 */ float R1VX;
    /* 0x64 */ float R1VY;
    /* 0x68 */ float R1VZ;
    /* 0x6C */ float R2VX;
    /* 0x70 */ float R2VY;
    /* 0x74 */ float R2VZ;
    /* 0x78 */ float ForceX;
    /* 0x7C */ float ForceY;
    /* 0x80 */ float ForceZ;
    /* 0x84 */ float StartColA;
    /* 0x88 */ float StartColR;
    /* 0x8C */ float StartColG;
    /* 0x90 */ float StartColB;
    /* 0x94 */ float EndColA;
    /* 0x98 */ float EndColR;
    /* 0x9C */ float EndColG;
    /* 0xA0 */ float EndColB;
    /* 0xA4 */ float R0A;
    /* 0xA8 */ float R0R;
    /* 0xAC */ float R0G;
    /* 0xB0 */ float R0B;
    /* 0xB4 */ float R1A;
    /* 0xB8 */ float R1R;
    /* 0xBC */ float R1G;
    /* 0xC0 */ float R1B;
    /* 0xC4 */ int TextureId;
    /* 0xC8 */ int BlendMode;
    /* 0xCC */ float SizeFinal;
    /* 0xD0 */ int NumFlipTextures;
    /* 0xD4 */ float FlipTextureRate;
    /* 0xD8 */ tResourceID InstId;
    /* 0xDC */ WScriptNullType Null;
};

// What a script asks for to fade an object.
struct tAddFadeData {
    tAddFadeData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddFadeData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Fade = 1.0f;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ float Fade;
    /* 0x8 */ WScriptNullType Null;
};

// What a script asks for to debounce an object.
struct tAddDebounceData {
    tAddDebounceData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tAddDebounceData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        Time = 1.0f;
        Null = null;
    }

    /* 0x0 */ tResourceID InstId;
    /* 0x4 */ float Time;
    /* 0x8 */ WScriptNullType Null;
};

// A moving object in the world. Only the members used by decompiled code are declared (PS2 offsets; the PSP
// build has ModifierBlock at 0x18). Virtual order from the retail vtable (0x00491028, 51 slots): slots 47-51
// are its new virtuals (slot 48 is setupOverlapSystem by symbol; the others follow the PSP declaration order).
class cUVScrollModifier;
class cTexFlipModifier;
class cPhysicsModifier;
class cEffectModifier;
class cTransformModifier;
class cWorldIntersectType;
struct tIntersectInfo;
class cRailModifier;
struct tAddUVScrollData;
struct tAddTexFlipData;
struct tAddBoostData;
struct tAddHaloData;
struct tAddRailData;
struct tAddMultiSplineData;
struct tAddRollerData;
struct tAddSplineData;
struct tParticleData;
struct tCollideInfo;
class cMoveNode : public cInstanceNode {
public:
    cMoveNode(const int id, tObjNodeType type, tInstanceRecord* instance);
    virtual ~cMoveNode();

    void addParticle(tAddParticleData* data);
    void addPosition(const t4Vector& position);
    void addSpline(const tAddSplineData& data);
    void addDynamicParticle(tParticleData* data, int mesh, const t4Vector& offset);
    void addMagnet(const t4Matrix& transform, float radius, float strength);
    void addParent(tInstanceRecord* parent, int mesh, const t4Vector& offset);
    void addUVScroll(const tAddUVScrollData& data);
    void addTexFlip(const tAddTexFlipData& data);
    void addBoost(const tAddBoostData& data);
    void addHalo(const tAddHaloData& data);
    void addRailModifier(cRailModifier* modifier);
    void addRail(const tAddRailData& data);
    void addAvaSpline(tInstanceRecord* instance); // the argument is unused
    void addRoller(const tAddRollerData& data, const tIntersectInfo* intersect, const tCollideInfo* collide);
    void transferFromOld(cInstanceNode* oldNode);
    void addPosition(const t4Matrix& transform);
    void onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);
    virtual int incFocusCount(tInstanceRecord* instance);
    virtual int decFocusCount(tInstanceRecord* instance);
    void addFade(const tAddFadeData& data);
    void addDebounce(const tAddDebounceData& data);
    void addModifierBlock();
    void preUpdateModifierBlock();
    bool hasIntersect() const;
    virtual void renderModel(const t4Matrix* animMats, int flags);
    // The modifier block's texture matrix and material block (PSP names).
    bool hasTextureMat() const;
    const t4Matrix* getTextureMat(t4Matrix& mat) const;
    bool hasMaterialBlock() const;
    const tMaterialBlockRecord* getMaterialBlock() const;
    cTransformModifier* getTransformModifier() const;
    int getParentMesh() const;
    // PSP names: forwarders to the modifier block.
    void remTransformModifier();
    void remUVScrollModifier();
    void remTexFlipModifier();
    void remPhysicsModifier();
    void remHaloModifier();
    void remEffectModifier();
    void fadeEffectModifier();
    int intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags);
    void transferEffectModifier(cMoveNode* node);
    bool shouldRebound();
    bool hasFocusCount() const;
    int getFocusCount() const;
    void postUpdateModifierBlock();
    void updateIntersectInfo(tIntersectInfo& info);
    void setDebounce(float time);
    void addSpline(const tAddMultiSplineData& data);
    void addUVScrollModifier(cUVScrollModifier* modifier);
    void addTexFlipModifier(cTexFlipModifier* modifier);
    void addPhysicsModifier(cPhysicsModifier* modifier);
    void addEffectModifier(cEffectModifier* modifier);
    void addTransformModifier(cTransformModifier* modifier);

    // cInstanceNode slots 24 and 25.
    virtual const t4Matrix* getRootTransform();
    virtual const t4Matrix* getRootTransform(tInstanceRecord* instance);
    virtual const t4Matrix* getInstAnimMats(tInstanceRecord* instance);
    virtual void signal(int signal, float value);
    virtual void update();
    virtual void render();
    virtual bool hasBoundBox();
    virtual const tBoundBox* getBoundBox() const;
    virtual void updateAnimState();
    virtual void setupOverlapSystem();
    virtual void restoreOverlapSystem();
    virtual void updateOverlapSystem();
    virtual void apply(); // cObjNode slot 3: updates the overlap system
    virtual void updateRootTransform();
    virtual bool isMoveNode();
    virtual void applyForce(const tIntersectInfo& info, const t4Vector& force);

    /* 0x1C */ tModifierBlock* ModifierBlock;
    /* 0x20 */ int Debounce;
    /* 0x24 */ float Fade;
    /* 0x28 */ bool TransferHack;
};

// A solid object instance (PSP name). Only the constructor decompiled code uses is declared.
class cObjectNode : public cMoveNode {
public:
    virtual ~cObjectNode();
    cObjectNode(const int id, tInstanceRecord* instance, int solid, bool forceVisible);
};

// Inline bodies (their out-of-line copies are in inline/movenode_361038).
inline cObjectNode::~cObjectNode()
{
}

// Inline bodies (their out-of-line copies are in inline/movenode_360DA0).
inline void cMoveNode::apply()
{
    updateOverlapSystem();
}

inline void cMoveNode::updateAnimState() {}

inline bool cMoveNode::isMoveNode()
{
    return true;
}

inline void cMoveNode::updateRootTransform()
{
    resetRootTransformDirty();
}

inline int cMoveNode::getParentMesh() const
{
    if (ModifierBlock != 0) {
        cTransformModifier* modifier = ModifierBlock->getTransformModifier();
        if (modifier != 0) {
            return modifier->getMesh();
        }
    }
    return 0;
}

inline cTransformModifier* cMoveNode::getTransformModifier() const
{
    if (ModifierBlock) {
        return ModifierBlock->getTransformModifier();
    }
    return 0;
}

inline bool cMoveNode::hasTextureMat() const
{
    return ModifierBlock && ModifierBlock->UVScroll;
}

inline bool cMoveNode::hasMaterialBlock() const
{
    return ModifierBlock && ModifierBlock->TexFlip;
}

inline const tMaterialBlockRecord* cMoveNode::getMaterialBlock() const
{
    return hasMaterialBlock() ? ModifierBlock->getMaterialBlock()
                              : ps2_ptr_cast<const tMaterialBlockRecord*>(Instance->m_MaterialBlock);
}

inline const t4Matrix* cMoveNode::getTextureMat(t4Matrix& mat) const
{
    return hasTextureMat() ? ModifierBlock->getTextureMat(mat) : 0;
}

inline void cMoveNode::remTransformModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remTransformModifier();
    }
}

inline void cMoveNode::remUVScrollModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remUVScrollModifier();
    }
}

inline void cMoveNode::remTexFlipModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remTexFlipModifier();
    }
}

inline void cMoveNode::remPhysicsModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remPhysicsModifier();
    }
}

inline void cMoveNode::remHaloModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remHaloModifier();
    }
}

inline void cMoveNode::remEffectModifier()
{
    if (ModifierBlock) {
        ModifierBlock->remEffectModifier();
    }
}

inline void cMoveNode::fadeEffectModifier()
{
    if (ModifierBlock) {
        ModifierBlock->fadeEffectModifier();
    }
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_MOVENODE_H */
