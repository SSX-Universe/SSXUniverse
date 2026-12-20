// Copied from SSX 3 (the decomp's src/visualfx/dynamicsprayfx.h).
#ifndef VISUALFX_DYNAMICSPRAYFX_H
#define VISUALFX_DYNAMICSPRAYFX_H

#include "common.h"
#include "ai/rider.h"
#include "render/particle.h"
#include "object/particledata.h"
#include "util/surfprop.h"

namespace ssx::online::ssx3::game {

// One spray emitter's profile: a tParticleData and 0x10 more bytes (stride 0xE8 in the ctor and setupEmitters).
struct tSprayProfile {
    /* 0x00 */ tParticleData Data;
    /* 0xD8 */ float Unknown[4]; // [0..2] scale the rider velocity / ground normal in the emitter updates
};

// The snow spray particle profiles (July 17 name, from dynamicsprayfx.cpp and _vt$15cDynamicSprayFX$6cRider;
// not in the PSP build). Its ctor fills ten emitter profiles; the members aren't mapped yet.
// One of cRiderHandler's bases on the PS2. It derives from cRider virtually; its pointer to the shared cRider is
// at 0x0 (its in-charge ctor __15cDynamicSprayFXi builds the cRider at 0x130). 0x130 bytes without cRider.
class cDynamicSprayFX : virtual public cRider {
public:
    cDynamicSprayFX();
    virtual ~cDynamicSprayFX();
    // Named like the other rider FX bases' reset, update and render (no PSP or July 17 name): what
    // cRiderHandler::resetRiderFX, updateRiderFX and renderRiderFX call, in that order.
    void reset();
    void update();
    void render();
    // Unnamed: takes a landing (see docs/unnamed_symbols.md).
    void addLanding(const t4Vector& pos, const t4Vector& normal, int surface, float speed, int unknown);
    // Unnamed: sets up each emitter from its particle data (see docs/unnamed_symbols.md).
    void setupEmitters(); // descriptive name
    // Unnamed: set from the rider's view index (see docs/unnamed_symbols.md).
    void resizeForView();
    // Unnamed: sets 0x18 to 1, clears 0x20 and picks 0x24 at random (see docs/unnamed_symbols.md).
    void resetBlink();
    // Unnamed: nudges pos by two random offsets along 0x50 and 0x40 (see docs/unnamed_symbols.md).
    void jitterPosition(t4Vector& pos); // descriptive name
    void updateLOD(); // descriptive name
    void updateHipEmitter(); // updates emitter 9 from the hip skeleton position
    void updateSnowTrail(); // descriptive name
    void updateSnowBuildup(); // updates emitter 8
    void updateBreathPuffs(); // updates emitter 4
    void updateImpact(); // updates emitters 5 and 6 (landing impacts)
    void updateCloudySpray(); // updates emitter 7 (cloudy spray)
    void findBones(); // looks up the skeleton indices
    void updateRockSpray(); // updates emitter 3
    void updateChunkySpray(); // updates emitters 2 and 1 (chunky spray)
    // Descriptive names (July 17 has no member names; the PSP build lacks the class).
    /* 0x04 */ float BodySnow; // the snow on the rider's body (emitter 9); landings raise it
    /* 0x08 */ float Unknown08;
    /* 0x0C */ int Unknown0C;
    /* 0x10 */ float SnowBuildup; // the snow built up on the board (emitter 8)
    /* 0x14 */ float BreathCount; // emitter 4's emission count (updateBreathPuffs)
    /* 0x18 */ int BreathOn; // emitter 4 blinks on while set
    /* 0x1C */ float BreathStrength; // emitter 4's glow, 0..1
    /* 0x20 */ float BreathTimer; // emitter 4's blink timer
    /* 0x24 */ float BreathPeriod; // emitter 4's blink period; a random value in [0.4, 0.5) after resetBlink
    /* 0x28 */ cDynamicColourEmitter* Emitters; // ten emitters
    /* 0x2C */ tSprayProfile* Profiles; // ten, one per emitter
    // The board bone's axes and position, read each update.
    /* 0x30 */ t4Vector BoardYAxis;
    /* 0x40 */ t4Vector BoardZAxis;
    /* 0x50 */ t4Vector BoardXAxis;
    /* 0x60 */ int NeedSetup; // update calls setupEmitters while set
    /* 0x64 */ char Unknown64[0x10];
    /* 0x74 */ float LastSpeed; // last frame's speed
    /* 0x78 */ int CurrentBone; // the bone emitter 9 emits from next (cycles through BoneIndices)
    /* 0x7C */ int* BoneIndices; // skeleton indices (allocation tag "BoneIndicies")
    /* 0x80 */ int BonesFound; // set by findBones
    /* 0x84 */ char Unknown84[0xC];
    /* 0x90 */ t4Vector SprayColour; // the render state's colour, doubled
    /* 0xA0 */ t4Vector BoardPos;
    /* 0xB0 */ int CanSpray; // cleared in the air, in some motion states and in NISes
    /* 0xB4 */ float Carve; // the lean less the braking; its sign picks the side emitter 7 sprays to
    /* 0xB8 */ float Speed;
    /* 0xBC */ float AbsSpeed;
    /* 0xC0 */ t4Vector VelocityDir; // the velocity, normalized
    /* 0xD0 */ const tSurfData* Surface; // the surface under the rider
    /* 0xD4 */ int RiderMotionState; // getMotionState()
    /* 0xD8 */ char UnknownD8[8];
    /* 0xE0 */ float LandingStrength; // the last landing (addLanding), decayed by updateImpact
    /* 0xE4 */ char UnknownE4[0xC];
    /* 0xF0 */ t4Vector LandingPos; // the last landing position
    /* 0x100 */ t4Vector LandingNormal; // the last landing normal
    /* 0x110 */ int LandingSurface;
    /* 0x114 */ int Unknown114; // addLanding's last argument
    /* 0x118 */ char Unknown118[8];
    /* 0x120 */ float ImpactAlpha; // the impact colour's alpha (updateImpact)
    /* 0x124 */ bool HasView; // 1 when the rider's view index is not negative
    /* 0x128 */ int LOD; // cRider::mRiderLOD when updateLOD last ran
    /* 0x12C */ float PressSide; // -1, 0 or 1 in press mode, by the animation and fakie
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_DYNAMICSPRAYFX_H */
