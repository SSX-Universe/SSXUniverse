// Copied from SSX 3 (the decomp's src/object/particlenode.h).
#ifndef OBJECT_PARTICLENODE_H
#define OBJECT_PARTICLENODE_H

#include "common.h"
#include "object/particledata.h"
#include "vector.h"
#include "object/movenode.h"
#include "object/instancenode.h"

namespace ssx::online::ssx3::game {

// MultiParticleInstFunc's arguments (PSP layout and names). Size 0x10.
struct tMultiParticleInstData {
    tMultiParticleInstData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tMultiParticleInstData(const WScriptNullType& null)
    {
        Id = 0;
        InstId.m_ID = 0xFFFFFFFF;
        Cmd = 0;
        Null = null;
    }

    /* 0x0 */ int Id;
    /* 0x4 */ tResourceID InstId;
    /* 0x8 */ int Cmd; // 0 adds the instance, anything else removes it
    /* 0xC */ WScriptNullType Null;
};

// MultiParticleFunc's arguments (PSP layout, which repeats tParticleData's fields). Size 0xE4.
struct tMultiParticleData : public tParticleData {
    tMultiParticleData() {}
    tMultiParticleData(const WScriptNullType& null)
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
        Id = 0;
        MaxInst = 128;
        Null = null;
    }

    /* 0xD8 */ int Id; // which cMultiParticleMan slot
    /* 0xDC */ int MaxInst;
    /* 0xE0 */ WScriptNullType Null;
};

// The arguments of AddDynamicParticleFunc, the PS2-only script function that adds a particle effect to a moving
// instance's mesh (no PSP counterpart, so no source name; see docs/unnamed_symbols.md). Size 0xF0.
struct tDynamicParticleData : public tParticleData {
    tDynamicParticleData()
    {
        InstId.m_ID = 0xFFFFFFFF;
    }
    tDynamicParticleData(const WScriptNullType& null)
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
        Mesh = 0;
        OffsetX = unknownDefaultFloat(0.0f);
        OffsetY = unknownDefaultFloat(0.0f);
        OffsetZ = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0xD8 */ tResourceID InstId;
    /* 0xDC */ int Mesh;
    /* 0xE0 */ float OffsetX; // the effect's offset, passed to cMoveNode::addDynamicParticle
    /* 0xE4 */ float OffsetY;
    /* 0xE8 */ float OffsetZ;
    /* 0xEC */ WScriptNullType Null;
};

// What a particle node is made from; the same layout as tAddParticleData.
struct tMakeParticleData : public tAddParticleData {
    tMakeParticleData() {}
    tMakeParticleData(const WScriptNullType& null) : tAddParticleData(null) {}
};

// A moving node that emits particles.
class cParticleNode : public cMoveNode {
public:
    cParticleNode(const int id, tInstanceRecord* instance, tMakeParticleData* data, cInstanceNode* oldNode);
    virtual ~cParticleNode();
    virtual void update();
};

// Inline bodies (their out-of-line copies are in inline/particlenode_361D50).
inline cParticleNode::~cParticleNode()
{
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_PARTICLENODE_H */
