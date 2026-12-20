// Copied from SSX 3 (the decomp's src/util/surfprop.h).
#ifndef UTIL_SURFPROP_H
#define UTIL_SURFPROP_H

#include "vector.h"

namespace ssx::online::ssx3::game {

// The kinds of surface a rider can be on (PSP names and values).
enum eSurfaceType {
    eST_Undefined = -1,
    eST_Default = 0,
    eST_Snow_Packed = 0,
    eST_Snow_Loose = 1,
    eST_Snow_Powder = 2,
    eST_Snow_DeepPowder = 3,
    eST_Ice_Surface = 4,
    eST_Water_Surface = 5,
    eST_Slush_Surface = 6,
    eST_Rock_Surface = 7,
    eST_Gravel_Surface = 8,
    eST_Wood_Surface = 9,
    eST_Metal_Surface = 10,
    eST_Glass_Surface = 11,
    eST_Sand_Surface = 12,
    eST_Impassable = 13,
    eST_BlackIce = 14,
    eST_Grass = 15,
    eST_Pavement = 16,
    eST_Concrete = 17,
    eST_Rock_WipeOut = 18,
    eST_Num = 19,
};

// The properties of one surface type. Size 0xB0; PSP member names.
struct tSurfData {
    /* 0x00 */ float Gravity;
    /* 0x04 */ float TerminalVelocity;
    /* 0x08 */ float Dig;
    /* 0x0C */ float MaxLeanAngle;
    /* 0x10 */ float AirHeight;
    /* 0x14 */ float PowderDepth1G;
    /* 0x18 */ float PowderDepth3G;
    /* 0x1C */ float PowderDamping;
    /* 0x20 */ float AutoBoostSpeed;
    /* 0x24 */ float AutoBoostFactor;
    /* 0x28 */ float SlopeFactorHeadMult;
    /* 0x2C */ float BackTurnHeadMult;
    /* 0x30 */ float TurnKickFlare;
    /* 0x34 */ float TurnHeadAdjustRate;
    /* 0x38 */ float TurnAdjustRate;
    /* 0x3C */ float LandingHardness;
    /* 0x40 */ float MaxLandingPenetrationVel;
    /* 0x44 */ bool IsResetSurface;
    /* 0x48 */ float WakeAlpha;
    /* 0x4C */ float WakeSpeed;
    /* 0x50 */ int CloudySprayActive;
    /* 0x54 */ float CloudySprayMaxHeight;
    /* 0x58 */ int ParticleSnowTrailActive;
    /* 0x5C */ float SnowBuildupAmount;
    /* 0x60 */ int ImpactActive;
    /* 0x64 */ int ImpactLarge;
    /* 0x68 */ float ImpactMultiplier;
    /* 0x6C */ float RockSprayChance;
    /* 0x70 */ float SmallChunkySprayChanceScale;
    /* 0x74 */ float LargeChunkySprayChanceScale;
    /* 0x78 */ int ChunksUseWakeVelocity;
    /* 0x7C */ float MinChunkWakeVelocityMult;
    /* 0x80 */ float MaxChunkWakeVelocityMult;
    /* 0x84 */ int HasVeryTightTurnWake;
    /* 0x88 */ int GrindingParticles;
    /* 0x8C */ int GrindingSparks;
    /* 0x90 */ t2Vector SlipFriction[4]; // PSP name
};

// Each surface's slip friction curve (four t2Vector points; PSP tunable names, one namespace per surface).
namespace Snow_Packed { extern t2Vector* PackedSlipFriction; }
namespace Snow_Loose { extern t2Vector* LooseSlipFriction; }
namespace Snow_Powder { extern t2Vector* PowderSlipFriction; }
namespace Snow_DeepPowder { extern t2Vector* DeepPowderSlipFriction; }
namespace Ice_Surface { extern t2Vector* IceSlipFriction; }
namespace Water_Surface { extern t2Vector* WaterSlipFriction; }
namespace Slush_Surface { extern t2Vector* SlushSlipFriction; }
namespace Rock_Surface { extern t2Vector* RidableRockSlipFriction; }
namespace Rock_WipeOut { extern t2Vector* WipeoutRockSlipFriction; }
namespace Gravel_Surface { extern t2Vector* GravelSlipFriction; }
namespace Wood_Surface { extern t2Vector* WoodSlipFriction; }
namespace Metal_Surface { extern t2Vector* MetalSlipFriction; }
namespace Glass_Surface { extern t2Vector* IceSlipFriction; }
namespace Sand_Surface { extern t2Vector* SandSlipFriction; }
namespace Impassable { extern t2Vector* ImpassableSlipFriction; }
namespace BlackIce { extern t2Vector* BlackIceSlipFriction; }
namespace Grass { extern t2Vector* GrassSlipFriction; }
namespace Pavement { extern t2Vector* PavementSlipFriction; }
namespace Concrete { extern t2Vector* ConcreteSlipFriction; }

class cSurfPropCache {
public:
    cSurfPropCache() {}
    void init();
    void purge();
    const tSurfData* getSurfData(eSurfaceType type) const { return &SurfData[type]; }

    /* 0x000 */ tSurfData SurfData[eST_Num];
};

} // namespace ssx::online::ssx3::game

#endif /* UTIL_SURFPROP_H */
