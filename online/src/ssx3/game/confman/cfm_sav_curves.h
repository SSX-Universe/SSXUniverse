// Copied from SSX 3 (the decomp's src/confman/cfm_sav_curves.h).
#ifndef CFM_SAV_CURVES_H
#define CFM_SAV_CURVES_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// The tuning curves (PSP cfm_sav::*; four (x, y) keys each, by speed in km/h): the physics curves and the surface
// slip-friction curves. Unlike cfm_sav.h's colours there is one copy of each, defined in func_00315A20's unit.
namespace cfm_sav {
    extern t2Vector Physics_BoardPress_kBPEasyBalanceRate[4];
    extern t2Vector Physics_BoardPress_kBPHardBalanceRate[4];
    extern t2Vector Physics_Cruise_kPowderTiltBwd[4];
    extern t2Vector Physics_Turn_kDigMult[4];
    extern t2Vector Physics_Turn_kMaxTurnKickAngle[4];
    extern t2Vector Physics_Turn_kKickAngleSpeed[4];
    extern t2Vector Physics_Turn_kLowSpeedRotation[4];
    extern t2Vector Physics_Turn_kSteerTuneMaxAttribEffect[4];
    extern t2Vector Physics_Turn_kSteerTuneMinAttribEffect[4];
    extern t2Vector Surface_Physics_BlackIce_BlackIceSlipFriction[4];
    extern t2Vector Surface_Physics_Concrete_ConcreteSlipFriction[4];
    extern t2Vector Surface_Physics_DeepPowder_DeepPowderSlipFriction[4];
    extern t2Vector Surface_Physics_Grass_GrassSlipFriction[4];
    extern t2Vector Surface_Physics_Gravel_GravelSlipFriction[4];
    extern t2Vector Surface_Physics_Ice_IceSlipFriction[4];
    extern t2Vector Surface_Physics_Impassable_ImpassableSlipFriction[4];
    extern t2Vector Surface_Physics_Loose_LooseSlipFriction[4];
    extern t2Vector Surface_Physics_Metal_MetalSlipFriction[4];
    extern t2Vector Surface_Physics_Packed_PackedSlipFriction[4];
    extern t2Vector Surface_Physics_Pavement_PavementSlipFriction[4];
    extern t2Vector Surface_Physics_Powder_PowderSlipFriction[4];
    extern t2Vector Surface_Physics_RidableRock_RidableRockSlipFriction[4];
    extern t2Vector Surface_Physics_Sand_SandSlipFriction[4];
    extern t2Vector Surface_Physics_Slush_SlushSlipFriction[4];
    extern t2Vector Surface_Physics_Water_WaterSlipFriction[4];
    extern t2Vector Surface_Physics_WipeoutRock_WipeoutRockSlipFriction[4];
    extern t2Vector Surface_Physics_Wood_WoodSlipFriction[4];
} // namespace cfm_sav

} // namespace ssx::online::ssx3::game

#endif
