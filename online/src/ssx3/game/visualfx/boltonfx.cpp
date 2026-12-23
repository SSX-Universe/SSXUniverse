// Copied from SSX 3 (the decomp's src/visualfx/boltonfx.cpp).
#include "visualfx/boltonfxinterface.h"
#include "visualfx/attachedemitterfx.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

tBoltOnSlot::tBoltOnSlot()
{
    mEmitterSlot = -1;
}

cBoltOnFXInterface::cBoltOnFXInterface(cRider* rider, cAttachedEmitterFX* emitters)
    : Unknown00(1), mRider(rider), mFERider(0), mAttachedEmitterFX(emitters)
{
    resetSlots();
}

cBoltOnFXInterface::cBoltOnFXInterface(cFERider* rider, cAttachedEmitterFX* emitters)
    : Unknown00(1), mRider(0), mFERider(rider), mAttachedEmitterFX(emitters)
{
    resetSlots();
}

void cBoltOnFXInterface::resetSlots()
{
    for (int i = 0; i < 15; i++) {
        mSlots[i].mEmitterSlot = -1;
    }
}

cBoltOnFXInterface::~cBoltOnFXInterface()
{
    for (int i = 0; i < 15; i++) {
        if (mSlots[i].mEmitterSlot != -1) {
            mAttachedEmitterFX->removeEmitter(mSlots[i].mEmitterSlot);
            mSlots[i].mEmitterSlot = -1;
        }
    }
}

int cBoltOnFXInterface::findSlot(int type, int unknown)
{
    for (int i = 0; i < 15; i++) {
        if (mSlots[i].mEmitterSlot != -1 && mSlots[i].Unknown4 == unknown && mSlots[i].mType == type) {
            return i;
        }
    }
    return addSlot(type, unknown);
}

int cBoltOnFXInterface::addSlot(int type, int unknown)
{
    for (int i = 0; i < 15; i++) {
        if (mSlots[i].mEmitterSlot == -1) {
            mSlots[i].mEmitterSlot = mAttachedEmitterFX->addEmitter(type, unknown);
            mSlots[i].Unknown4 = unknown;
            mSlots[i].mType = type;
            return i;
        }
    }
    return 0;
}

void cBoltOnFXInterface::assignCharBolts()
{
    int used[15];
    for (int z = 14; z >= 0; z--) {
        used[z] = 0;
    }
    // ONLINE: the pieces the outfit wears (../../outfit.h), in place of the career's fitted bolts of the character.
    const std::vector<tRiderBuild::tBolt>& worn = mFERider ? mFERider->Bolts : SSXApp->Build[mRider->getAIIndex()].Bolts;
    int count = static_cast<int>(worn.size());
    tBoltOnSlot* slots = mSlots;
    const tRiderBuild::tBolt* bolt = worn.data();
    for (int i = 0; i < count; i++, bolt++) {
        int kind = bolt->SpecialID;
        if (kind == -1) {
            continue;
        }
        for (int j = 0; j < 2; j++) {
            int item = bolt->SpecialIDs[j];
            if (item == -1) {
                continue;
            }
            if (kind >= 50) {
                used[findSlot(kind - 50, item)] = 1;
                used[findSlot(kind - 49, item)] = 1;
            } else {
                used[findSlot(kind, item)] = 1;
            }
        }
    }
    for (int k = 0; k < 15; k++) {
        if (slots[k].mEmitterSlot != -1 && !used[k]) {
            mAttachedEmitterFX->removeEmitter(slots[k].mEmitterSlot);
            slots[k].mEmitterSlot = -1;
        }
    }
    Unknown00 = 0;
}

// Calls assignCharBolts on the object when its first word is set.
void updateBoltOnFX(void* object)
{
    if (*(int*)object) {
        static_cast<cBoltOnFXInterface*>(object)->assignCharBolts();
    }
}

} // namespace ssx::online::ssx3::game
