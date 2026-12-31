// Copied from the SSX 3 port (games/ssx3/port/game/cheats.cpp).
#include "ssx/core/same_math.h"
#include "common.h"
#include "cheats.h"

#include "ai/airpredictor.h"
#include "ai/rider.h"
#include "ai/riderhandler.h"
#include "outside.h"

#include <math.h>

namespace ssx::online::ssx3::game {

// Gets a rider who lies after a fall up where they are, facing along the course, as cResetControl would there.
static void stand_up(cRider* rider)
{
    const t4Vector pos = rider->Orientation.P;
    const t4Vector front(ssx::same::Cos(rider->PathHeading), ssx::same::Sin(rider->PathHeading), 0.0f, 0.0f);
    rider->putAt(pos, front, 0.0f, kAID_CruiseFwd);
    rider->cleanupAfterPutAt(false);
    rider->setControlState(CS_NaturalAir);
    rider->setMotionState(MS_Air);
}

bool port_speed_uncapped()
{
    return SSXApp->Modifiers.NoSpeedLimit;
}

float port_speed_limit(float limit)
{
    // 1000 km/h: beyond it a rider crosses more than 4 m in a 60th of a second, and falls through the snow.
    return port_speed_uncapped() ? 1000.0f * (100.0f / 3.6f) : limit;
}

float port_boost_force(const cRider* rider, float force)
{
    // Without a force of the game's the rider brakes, or faces the wrong way: not then either.
    if (!SSXApp->Modifiers.FastAcceleration || force <= 0.0f) {
        return force;
    }
    // Four times what the game gives is little, as most speed comes from the slope: a push of about 0 to 100 km/h in two
    // seconds as well, which fades towards the 120 km/h that riders usually reach.
    constexpr float kPush = 2500.0f;
    const float share = 1.0f - ~rider->Velocity / 3333.3335f;
    return force * 4.0f + (share > 0.0f ? kPush * share : 0.0f);
}

bool port_reset_refused(cRider* rider)
{
    if (!SSXApp->Modifiers.NoReset || rider->isComputer()) {
        return false;
    }
    // ONLINE: but not out of the world, where there is nothing to land on (cRider::updateSplit3): that fall has no end.
    if (rider->AirPredictor->isSimDone() && rider->AirPredictor->getAirTimeLeft() > 45.0f) {
        return false;
    }
    if (rider->getMotionState() == MS_Wipeout) {
        stand_up(rider);
    }
    return true;
}

} // namespace ssx::online::ssx3::game
