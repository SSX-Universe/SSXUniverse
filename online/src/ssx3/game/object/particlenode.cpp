// Copied from SSX 3 (the decomp's src/object/particlenode.cpp).
#include "common.h"
#include "outside.h"
#include "object/particlenode.h"
#include "object/modifierblock.h"
#include "wscript/wscriptman.h"
#include "util/objectinterface.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

cMultiParticleMan* cMultiParticleMan::TheMultiParticleMan = 0;
// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A4030[] = "InstIds";
char D_004A4038[] = "Emitter";

// Takes over the instance from the node that drove it before, then starts the particles.
cParticleNode::cParticleNode(const int id, tInstanceRecord* instance, tMakeParticleData* data,
                             cInstanceNode* oldNode)
    : cMoveNode(id, ATYPE_PARTICLE, instance)
{
    transferFromOld(oldNode);
    addParticle(data);
}

// The node goes away once it has no effects left.
void cParticleNode::update()
{
    cMoveNode::update();
    if (ModifierBlock != 0 && ModifierBlock->Effect.getNext() != 0) {
        return;
    }
    delete this;
}

cMultiParticleMan::cMultiParticleMan()
{
    TheMultiParticleMan = this;
    for (int i = 0; i < 4; i++) {
        Particles[i] = 0;
    }
}

cMultiParticleMan::~cMultiParticleMan()
{
    for (int i = 0; i < 4; i++) {
        delete Particles[i];
    }
    TheMultiParticleMan = 0;
}

void cMultiParticleMan::addParticle(int index, tParticleData* data, int maxInst)
{
    if (index >= 0 && index < 4 && Particles[index] == 0) { // ONLINE: the slot is checked
        Particles[index] = new cMultiParticle(data, maxInst);
    }
}

// ONLINE: a thing can come into view before the script that sets up its effect has run. The PS2 reads and writes at address
// 0 then, which harms nothing there.
void cMultiParticleMan::addInst(int index, tResourceID resourceID)
{
    if (index < 0 || index >= 4 || Particles[index] == 0) {
        return;
    }
    Particles[index]->addInst(resourceID);
}

void cMultiParticleMan::remInst(int index, tResourceID resourceID)
{
    if (index < 0 || index >= 4 || Particles[index] == 0) { // ONLINE: as above
        return;
    }
    Particles[index]->remInst(resourceID);
}

void cMultiParticleMan::reset()
{
    for (int i = 0; i < 4; i++) {
        delete Particles[i];
        Particles[i] = 0;
    }
}

void cMultiParticleMan::unloadSection(unsigned int sectionId)
{
    for (int i = 0; i < 4; i++) {
        if (Particles[i] != 0) {
            Particles[i]->unloadSection(sectionId);
        }
    }
}

void cMultiParticleMan::update()
{
    for (int i = 0; i < 4; i++) {
        if (Particles[i] != 0) {
            Particles[i]->update();
        }
    }
}

void cMultiParticleMan::render()
{
    for (int i = 0; i < 4; i++) {
        if (Particles[i] != 0) {
            Particles[i]->render();
        }
    }
}

cMultiParticle::cMultiParticle(tParticleData* data, int maxInst)
{
    MaxInst = maxInst;
    NumInst = 0;
    Particle = new tParticleData;
    MEM_copy(Particle, data, sizeof(tParticleData));
    setupMultiParticle();
    BoundBox = Emitter->BoundBox;
    Offset = t4Vector(Emitter->Emitter.Position.x, Emitter->Emitter.Position.y, Emitter->Emitter.Position.z, 0.0f);
}

cMultiParticle::~cMultiParticle()
{
    delete Particle;
    delete[] InstIds;
    delete Emitter;
}

// An instance id that starts out invalid, as the PSP build tResourceID default constructor does. Our tResourceID
// has an empty default constructor: giving it this one changes 14 functions in other units that retail builds
// without the store. Same device as tRailInstId in object/flexrailnode.
struct tParticleInstId {
    tParticleInstId() { Id.m_ID = 0xFFFFFFFF; }

    tResourceID Id;
};

// Makes the instance list (every slot invalid) and the emitter.
void cMultiParticle::setupMultiParticle()
{
    InstIds = &(new tParticleInstId[MaxInst])->Id;
    Emitter = new cStaticEmitter;
    for (int i = 0; i < MaxInst; i++) {
        InstIds[i].m_ID = 0xFFFFFFFF;
    }
    Emitter->setupEmitter(t4Matrix::Identity, Particle);
}

// Steps the effect's emitter by one frame.
void cMultiParticle::update()
{
    Emitter->update(TICK_DT);
}

// Drops the instances of a section, filling each gap with the last instance.
void cMultiParticle::unloadSection(unsigned int sectionId)
{
    for (int i = 0; i < NumInst; i++) {
        if (InstIds[i].m_Section == sectionId) {
            NumInst--;
            if (i < NumInst) {
                InstIds[i] = InstIds[NumInst];
                i--;
            } else {
                InstIds[i].m_ID = 0xFFFFFFFF;
            }
        }
    }
}

void cMultiParticle::addInst(tResourceID resourceID)
{
    if (NumInst < MaxInst) {
        InstIds[NumInst++] = resourceID;
    }
}

void cMultiParticle::remInst(tResourceID resourceID)
{
    for (int i = 0; i < NumInst; i++) {
        if (InstIds[i] == resourceID) {
            NumInst--;
            if (i < NumInst) {
                InstIds[i] = InstIds[NumInst];
            } else {
                InstIds[i].m_ID = 0xFFFFFFFF;
            }
            return;
        }
    }
}

// Draws the effect's emitter once at each instance, with the bounding box moved to the instance.
// Each translation row is read in place and copied: t4Matrix::getOffset (by value) computes the matrix address
// first, and a reference-returning getOffset breaks other matches.
void cMultiParticle::render()
{
    for (int i = 0; i < NumInst; i++) {
        tInstanceRecord* instance = cObjectInterface::getWorld()->getInstanceResource(InstIds[i]);
        if (instance != 0) {
            tBoundBox box = BoundBox;
            box.MinPoint += t4Vector(static_cast<const t4Vector&>(instance->m_fmTransform.Rows.Offset));
            box.MaxPoint += t4Vector(static_cast<const t4Vector&>(instance->m_fmTransform.Rows.Offset));
            Emitter->render(box, t4Vector(static_cast<const t4Vector&>(instance->m_fmTransform.Rows.Offset)) + Offset);
        }
    }
}

} // namespace ssx::online::ssx3::game
