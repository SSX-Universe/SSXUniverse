// Copied from SSX 3 (the decomp's src/animation/cfmsavcurves.cpp).
// descriptive file name: a unit with only cfm_sav tuning data (the physics and surface slip-friction curves, cfm_sav's colours) and its static initialiser; no PSP or prototype name, it sits between animation/gameanimmap and bx/bigfile
#include "common.h"
#include "confman/cfm_sav_curves.h"
#include "vector.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The static initialiser of the unit holding the tuning curves' defaults (DevvyDont: animation/gameanimmap.cpp).
// Its objects in retail order: the nine physics curves, cfm_sav's Render colours, 18 surface slip-friction curves,
// then cfm_sav's FE_HUD colours. Its symbol gets this name through config/static_inits.txt.
// PORT: written for the port (retail's body is code GCC generates). Called with 1 and priority 0xFFFF, retail's
// body constructs the unit's static objects; called with 0, it destroys them. The port's compiler constructs and
// destroys the same objects with its own static initialisation, and nothing calls the $I/$D stubs, so it is empty.
void func_00315A20(int unknown1, int unknown2) {}

// The physics tuning curves' defaults, four (x, y) keys each; ai/motion/groundmotion.cpp points kPowderTiltBwd and
// the others at them. PSP: cfm_def data for the names in the comments.
t2Vector cfm_sav::Physics_BoardPress_kBPEasyBalanceRate[4] = { t2Vector(0.0f, 0.2f), t2Vector(0.4f, 0.4f), t2Vector(0.6f, 0.4f), t2Vector(1.0f, 0.2f) }; // Physics::BoardPress::kBPEasyBalanceRate
t2Vector cfm_sav::Physics_BoardPress_kBPHardBalanceRate[4] = { t2Vector(0.0f, 0.3f), t2Vector(0.4f, 1.2f), t2Vector(0.6f, 1.2f), t2Vector(1.0f, 0.3f) }; // Physics::BoardPress::kBPHardBalanceRate
t2Vector cfm_sav::Physics_Cruise_kPowderTiltBwd[4] = { t2Vector(0.0f, 0.2f), t2Vector(40.5176f, 0.805553f), t2Vector(50.9451f, 0.356078f), t2Vector(120.0f, 0.250163f) }; // Physics::Cruise::kPowderTiltBwd
t2Vector cfm_sav::Physics_Turn_kDigMult[4] = { t2Vector(0.0f, 1.75079f), t2Vector(49.3754f, 1.73486f), t2Vector(79.9712f, 1.75106f), t2Vector(120.0f, 0.885143f) }; // Physics::Turn::kDigMult
t2Vector cfm_sav::Physics_Turn_kMaxTurnKickAngle[4] = { t2Vector(0.0f, 40.9596f), t2Vector(20.8278f, 10.0f), t2Vector(50.0837f, 10.0f), t2Vector(120.0f, 10.0f) }; // Physics::Turn::kMaxTurnKickAngle
t2Vector cfm_sav::Physics_Turn_kKickAngleSpeed[4] = { t2Vector(0.0f, 1.06141f), t2Vector(20.6548f, 1.1026f), t2Vector(68.0f, 1.02288f), t2Vector(120.0f, 1.0f) }; // Physics::Turn::kKickAngleSpeed
t2Vector cfm_sav::Physics_Turn_kLowSpeedRotation[4] = { t2Vector(0.0f, 0.0f), t2Vector(22.6156f, 0.0f), t2Vector(41.7135f, 0.0f), t2Vector(120.0f, 0.0f) }; // Physics::Turn::kLowSpeedRotation
t2Vector cfm_sav::Physics_Turn_kSteerTuneMaxAttribEffect[4] = { t2Vector(0.0f, 0.951111f), t2Vector(45.6113f, 0.952905f), t2Vector(100.227f, 0.950553f), t2Vector(120.0f, 0.903347f) }; // Physics::Turn::kSteerTuneMaxAttribEffect
t2Vector cfm_sav::Physics_Turn_kSteerTuneMinAttribEffect[4] = { t2Vector(0.0f, 0.80397f), t2Vector(40.0975f, 0.764116f), t2Vector(90.9056f, 0.765603f), t2Vector(120.0f, 0.700026f) }; // Physics::Turn::kSteerTuneMinAttribEffect

// The surface slip-friction curves (PSP <Surface>::cfm_def Surface_Physics_<X>_<X>SlipFriction data; the PSP has 19,
// Glass reusing Ice's, so the names are not assigned here).
t2Vector cfm_sav::Surface_Physics_BlackIce_BlackIceSlipFriction[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector cfm_sav::Surface_Physics_Concrete_ConcreteSlipFriction[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector cfm_sav::Surface_Physics_DeepPowder_DeepPowderSlipFriction[4] = { t2Vector(0.0f, 0.011993f), t2Vector(25.0f, 0.133337f), t2Vector(81.0f, 0.266671f), t2Vector(120.0f, 0.350004f) };
t2Vector cfm_sav::Surface_Physics_Grass_GrassSlipFriction[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector cfm_sav::Surface_Physics_Gravel_GravelSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_Ice_IceSlipFriction[4] = { t2Vector(0.0f, 0.00385f), t2Vector(18.0f, 0.070517f), t2Vector(82.0f, 0.070517f), t2Vector(120.0f, 0.070517f) };
t2Vector cfm_sav::Surface_Physics_Impassable_ImpassableSlipFriction[4] = { t2Vector(0.0f, 0.017f), t2Vector(67.0f, 0.256667f), t2Vector(97.0f, 0.756667f), t2Vector(120.0f, 1.67f) };
t2Vector cfm_sav::Surface_Physics_Loose_LooseSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_Metal_MetalSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_Packed_PackedSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(30.0f, 0.05f), t2Vector(80.0f, 0.116666f), t2Vector(120.0f, 0.133333f) };
t2Vector cfm_sav::Surface_Physics_Pavement_PavementSlipFriction[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector cfm_sav::Surface_Physics_Powder_PowderSlipFriction[4] = { t2Vector(0.0f, 0.012039f), t2Vector(28.0f, 0.133334f), t2Vector(83.0f, 0.266667f), t2Vector(120.0f, 0.316667f) };
t2Vector cfm_sav::Surface_Physics_RidableRock_RidableRockSlipFriction[4] = { t2Vector(0.0f, 0.0566666f), t2Vector(50.0f, 0.0566666f), t2Vector(80.6f, 0.123333f), t2Vector(120.0f, 0.123333f) };
t2Vector cfm_sav::Surface_Physics_Sand_SandSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_Slush_SlushSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_Water_WaterSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };
t2Vector cfm_sav::Surface_Physics_WipeoutRock_WipeoutRockSlipFriction[4] = { t2Vector(0.0f, 0.004f), t2Vector(40.0f, 0.017f), t2Vector(80.0f, 0.04f), t2Vector(120.0f, 0.07f) };
t2Vector cfm_sav::Surface_Physics_Wood_WoodSlipFriction[4] = { t2Vector(0.0f, 0.0f), t2Vector(67.0f, 0.14641f), t2Vector(101.0f, 0.413075f), t2Vector(120.0f, 0.900004f) };

// The $I stub of func_00315A20's unit: it runs the construction half of that unit's static initialiser.
// Unnamed (func_00315A20): the unit's initialiser; the second argument is compared with 0xFFFF.
void func_00315A20(int unknown1, int unknown2);

void func_00316878()
{
    func_00315A20(1, 0xFFFF);
}

} // namespace ssx::online::ssx3::game
