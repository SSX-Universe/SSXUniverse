// Copied from SSX 3 (the decomp's src/object/particlenode.h).
#ifndef OBJECT_PARTICLENODE_H
#define OBJECT_PARTICLENODE_H

#include "common.h"
#include "vector.h"
#include "object/movenode.h"
#include "object/instancenode.h"

namespace ssx::online::ssx3::game {

// A particle effect's parameters (PSP names). Size
// 0xD8 (the size cParticleModifier saves to a replay).
struct tParticleData {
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
};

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

// A particle effect made of several emitters. Only what decompiled code uses is declared.
class cStaticEmitter;
struct tResourceID;

class cMultiParticle {
public:
    cMultiParticle(tParticleData* data, int maxInst);
    void setupMultiParticle();
    ~cMultiParticle();
    void unloadSection(unsigned int sectionId);
    void update();
    void render();
    void remInst(tResourceID resourceID);
    void addInst(tResourceID resourceID);

    /* 0x00 */ int MaxInst;
    /* 0x04 */ int NumInst;
    /* 0x08 */ tParticleData* Particle;
    /* 0x0C */ tResourceID* InstIds;
    /* 0x10 */ cStaticEmitter* Emitter;
    /* 0x20 */ tBoundBox BoundBox;
    /* 0x40 */ t4Vector Offset;
};

// The multi-particle effects in play. Size 0x10.
class cMultiParticleMan {
public:
    cMultiParticleMan();
    ~cMultiParticleMan();
    void reset();
    void update();
    void render();
    void remInst(int index, tResourceID resourceID);
    void unloadSection(unsigned int sectionId);
    void addParticle(int index, tParticleData* data, int maxInst);
    void addInst(int index, tResourceID resourceID);

    /* 0x0 */ cMultiParticle* Particles[4];

    static cMultiParticleMan* TheMultiParticleMan;
};

// Inline bodies (their out-of-line copies are in inline/particlenode_361D50).
inline cParticleNode::~cParticleNode()
{
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_PARTICLENODE_H */
