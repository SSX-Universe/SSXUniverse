// Copied from SSX 3 (the decomp's src/object/particlenode.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "outside.h"
#include "object/particlenode.h"
#include "object/modifierblock.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).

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

// An instance id that starts out invalid, as the PSP build tResourceID default constructor does. Our tResourceID
// has an empty default constructor: giving it this one changes 14 functions in other units that retail builds
// without the store. Same device as tRailInstId in object/flexrailnode.
struct tParticleInstId {
    tParticleInstId() { Id.m_ID = 0xFFFFFFFF; }

    tResourceID Id;
};

} // namespace ssx::online::ssx3::game
