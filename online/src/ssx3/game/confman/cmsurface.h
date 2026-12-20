// Copied from SSX 3 (the decomp's src/confman/cmsurface.h).
#ifndef CMSURFACE_H
#define CMSURFACE_H

namespace ssx::online::ssx3::game {

// Tuning constants (confman, namespace cfm_sav), named from the SSX 3 GameCube build's confman headers; the
// PS2 values are the same. Only the constants the decompiled code uses are listed. They fold into each
// unit's .lit4 like plain literals.
namespace cfm_sav {
    const float Surface_Physics_DeepPowder_DeepPowderAirHeight = 40.075283f;
    const float Surface_Physics_DeepPowder_DeepPowderAutoBoostFactor = 0.50002646f;
    const float Surface_Physics_DeepPowder_DeepPowderAutoBoostSpeed = 29.996546f;
    const float Surface_Physics_DeepPowder_DeepPowderDig = 3.5005493f;
    const float Surface_Physics_DeepPowder_DeepPowderGravity = 999.13531f;
    const float Surface_Physics_DeepPowder_DeepPowderLandingHardness = 0.50487947f;
    const float Surface_Physics_DeepPowder_DeepPowderMaxLandingPenetrationVel = 1445.3982f;
    const float Surface_Physics_DeepPowder_DeepPowderMaxLeanAngle = 45.000061f;
    const float Surface_Physics_DeepPowder_DeepPowderPowderDamping = 2.3043401f;
    const float Surface_Physics_DeepPowder_DeepPowderPowderDepth1G = 29.574396f;
    const float Surface_Physics_DeepPowder_DeepPowderPowderDepth3G = 59.989635f;
    const float Surface_Physics_Ice_IceAirHeight = 2.0092037f;
    const float Surface_Physics_Ice_IceAutoBoostFactor = 3.0004663f;
    const float Surface_Physics_Ice_IceAutoBoostSpeed = 64.023888f;
    const float Surface_Physics_Ice_IceDig = 1.5003844f;
    const float Surface_Physics_Ice_IceGravity = 1350.9349f;
    const float Surface_Physics_Ice_IceMaxLeanAngle = 29.99914f;
    const float Surface_Physics_Ice_IcePowderDamping = 4.0524116f;
    const float Surface_Physics_Ice_IcePowderDepth3G = 2.1867816f;
    const float Surface_Physics_Ice_IceTurnHeadAdjustRate = 36.627041f;
    const float Surface_Physics_Impassable_ImpassableAirHeight = 18.860273f;
    const float Surface_Physics_Impassable_ImpassableAutoBoostSpeed = 36.164536f;
    const float Surface_Physics_Impassable_ImpassableDig = 3.1581662f;
    const float Surface_Physics_Impassable_ImpassableGravity = 997.97992f;
    const float Surface_Physics_Impassable_ImpassableMaxLeanAngle = 52.506832f;
    const float Surface_Physics_Impassable_ImpassablePowderDamping = 2.974611f;
    const float Surface_Physics_Impassable_ImpassablePowderDepth1G = 29.275131f;
    const float Surface_Physics_Impassable_ImpassablePowderDepth3G = 59.772362f;
    const float Surface_Physics_Loose_LooseDig = 1.9999965f;
    const float Surface_Physics_Loose_LooseMaxLeanAngle = 50.001099f;
    const float Surface_Physics_Packed_PackedAutoBoostSpeed = 51.00103f;
    const float Surface_Physics_Packed_PackedDig = 3.499604f;
    const float Surface_Physics_Packed_PackedMaxLeanAngle = 45.002556f;
    const float Surface_Physics_Powder_PowderAirHeight = 30.034382f;
    const float Surface_Physics_Powder_PowderAutoBoostFactor = 0.50000638f;
    const float Surface_Physics_Powder_PowderAutoBoostSpeed = 40.49707f;
    const float Surface_Physics_Powder_PowderDig = 4.4999876f;
    const float Surface_Physics_Powder_PowderGravity = 1151.3116f;
    const float Surface_Physics_Powder_PowderLandingHardness = 0.64289057f;
    const float Surface_Physics_Powder_PowderMaxLandingPenetrationVel = 1474.5828f;
    const float Surface_Physics_Powder_PowderMaxLeanAngle = 39.997746f;
    const float Surface_Physics_Powder_PowderPowderDamping = 2.2999163f;
    const float Surface_Physics_Powder_PowderPowderDepth1G = 20.045794f;
    const float Surface_Physics_Powder_PowderPowderDepth3G = 50.003433f;
    const float Surface_Physics_RidableRock_RidableRockAirHeight = 2.0565615f;
    const float Surface_Physics_RidableRock_RidableRockAutoBoostFactor = 0.50234312f;
    const float Surface_Physics_RidableRock_RidableRockAutoBoostSpeed = 60.039776f;
    const float Surface_Physics_RidableRock_RidableRockDig = 0.11499996f;
    const float Surface_Physics_RidableRock_RidableRockGravity = 1299.373f;
    const float Surface_Physics_RidableRock_RidableRockMaxLeanAngle = 14.925896f;
    const float Surface_Physics_RidableRock_RidableRockPowderDepth3G = 1.5185759f;
}

} // namespace ssx::online::ssx3::game

#endif
