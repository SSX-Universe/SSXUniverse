// Copied from SSX 3 (the decomp's src/object/boostmodifier.cpp).
#include "common.h"
#include "object/worldrecords.h"
#include "ai/rider.h"
#include "object/physicsmodifier.h"
#include "outside.h"
#include "ai/being.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

cBoostModifier::cBoostModifier(const tAddBoostData& data, tInstanceRecord* instance)
{
    Instance = instance;
    Type = static_cast<short>(data.Type);
    BoostTime = static_cast<int>(data.BoostTime * SSXApp->getTimerHz());
    Boost = t4Vector(data.BoostX, data.BoostY, data.BoostZ, 0.0f);
    MaxSpeed = data.MaxSpeed * 100.0f;
    Drag = data.Drag;
    Time = Type == 1 ? BoostTime : 0;
}

// A timed boost (type 1) or one that is not running yet boosts every being touching the pad; negative
// drag slows them instead.
void cBoostModifier::update()
{
    Active = false;
    if (Type == 0) {
        Active = true;
    }
    if (Time > 0) {
        Time--;
        if (Time > 0) {
            Active = true;
        }
    }
    boostStart();
    if (Type == 1 || Time <= 0) {
        for (int i = 0; i < cObjectInterface::getNumBeings(); i++) {
            cRider* being = cObjectInterface::getBeing(i);
            if (being->isIntersecting(Instance)) {
                Active = true;
                if (Drag < 0.0f) {
                    applyDrag(being);
                } else {
                    applyBoost(being);
                }
            }
        }
    }
    boostEnd();
}

void cBoostModifier::applyDrag(cRider* being)
{
    const t4Vector& boost = (being->getVelocity() * (Drag + 1.0f)) * cObjectInterface::getUpdateTime();
    being->applyBoost(boost);
}

// Pushes the being along the boost until its speed that way reaches the maximum.
void cBoostModifier::applyBoost(cRider* being)
{
    float excess = MaxSpeed - being->getVelocity() * Boost;
    if (excess > 0.0f) {
        t4Vector boost = ((Boost * excess) * Drag) * cObjectInterface::getUpdateTime();
        being->applyBoost(boost);
    }
}

void cBoostModifier::signal(int signal, float value)
{
    if (signal == 600) {
        Time = BoostTime;
    }
}

} // namespace ssx::online::ssx3::game
