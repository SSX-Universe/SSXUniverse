// Copied from SSX 3 (the decomp's src/visualfx/cheatfx.cpp).
#include "common.h"
#include "visualfx/cheatfx.h"

#include "outside.h"

namespace ssx::online::ssx3::game {

// ONLINE: it is on for a whole event or not at all, so it is never ended (tModifiers::Spectral).
void cCheatFX::update()
{
    if (isComputer() || !SSXApp->Modifiers.Spectral) {
        return;
    }
    UberState = eUS_UltraUber;
    mAllowNaturalAir = 0;
    BoostPowerBar = 1.0f;
    UberStateSec = 60.0f;
    TrickBoostSec = 60.0f;
    SpeedBoostSec = 60.0f;
    mBoostMode = kBOOST_Unlimited;
    const float accelRate = mUltraBoostAccelerationRate;
    const float turnRate = mUltraTightTurningRate;
    if (BoostWarp > 0.0f) {
        float speed = ~Velocity;
        if (speed < mMinUltraBoostVelocity && speed != 0.0f) {
            Velocity = !Velocity;
            Velocity *= mMinUltraBoostVelocity * accelRate + speed * (1.0f - accelRate);
            speed = ~Velocity;
        }
        if (mUltraTightTurningRate != 0.0f) {
            if (~SlipDir > 0.001f && ~Velocity > 0.0001f) {
                Velocity = !SlipDir * (speed * turnRate)
                           + !Velocity * (speed * (1.0f - turnRate));
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
