// Copied from SSX 3 (the decomp's src/visualfx/attachedemitterfx.h).
#ifndef VISUALFX_ATTACHEDEMITTERFX_H
#define VISUALFX_ATTACHEDEMITTERFX_H

#include "common.h"
#include "render/particle.h"
#include "object/particlenode.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

class cAnimModel;
class cRider;
class cFERider;

// One entry of the emitter type table (no source name). Size 0x110; it starts with the particle data. The other
// member names are descriptive, from how cAttachedEmitterFX's update reads them (DevvyDont's analysis).
struct tAttachedEmitterType {
    /* 0x000 */ tParticleData Particle;
    /* 0x0D8 */ float VelScale;         // the rider velocity's factor
    /* 0x0DC */ float NormalScale;      // the ground normal's factor
    /* 0x0E0 */ float NormalSpeedScale; // the ground normal's factor times the speed
    /* 0x0E4 */ float OffsetX;          // the offset from the bone
    /* 0x0E8 */ float OffsetY;
    /* 0x0EC */ float OffsetZ;
    /* 0x0F0 */ float DirX;             // extra velocity in bone space
    /* 0x0F4 */ float DirY;
    /* 0x0F8 */ float DirZ;
    /* 0x0FC */ float MinSpeed;         // emits only from this speed (km/h)
    /* 0x100 */ float MaxSpeed;         // up to this one
    /* 0x104 */ float Chance;           // below 0.99, the chance to emit per frame
    /* 0x108 */ float Pulse;            // below 0.99, the threshold on a noise pulse
    /* 0x10C */ float PulseRate;        // the pulse phase's rate
};

// The emitter type table (20 entries) and the number of cAttachedEmitterFX objects using it.
extern tAttachedEmitterType* gpAttachedEmitterTypes;
extern int gNumAttachedEmitters;

// Load the emitter type data; each is defined in its own _Unknown unit.
void fillEmitterTypes0To9();
void fillEmitterTypes10To19();
// Empty on the PS2; each is defined in its own _Unknown unit.
void func_002F8FF8();
void func_002FA5F8();

// A dynamic emitter attached to a rider. The name is the retail allocation tag. Size 0x210.
class cAttachedDynamicEmitter : public cDynamicEmitter {
public:
    cAttachedDynamicEmitter();
    virtual ~cAttachedDynamicEmitter();

    /* 0x200 */ int Unknown200; // set from the second argument of addEmitter
    /* 0x204 */ int Unknown204; // 1 while stopEmitter has set it
    /* 0x208 */ float Unknown208; // the pulse phase (0 to 4), advanced by updateAttachedEmitters
    /* 0x20C */ tAttachedEmitterType* mType;
};

// The emitters attached to one rider (or front-end rider). The name is the retail allocation tag. Size 0xA8.
class cAttachedEmitterFX {
public:
    cAttachedEmitterFX(cRider* rider);
    cAttachedEmitterFX(cFERider* rider);
    virtual ~cAttachedEmitterFX();
    void init(); // takes a reference on the type table and clears the emitters
    void setAnimModel(cAnimModel* model); // descriptive name
    void func_002F1A00();
    void render(); // ONLINE: what they give off, for the online engine to draw (visualfx/fxworld.h)
    int addEmitter(int type, int unknown); // starts an emitter of the type; returns its slot or -1
    void removeEmitter(int slot);             // deletes the emitter in the slot
    void stopEmitter(int slot);
    void startEmitter(int slot);
    void disableEmitter(int slot); // descriptive name
    void enableEmitter(int slot); // descriptive name
    void findBones(); // looks up the bone indices

    /* 0x00 */ int mBonesFound;
    /* 0x04 */ int mBoneIndices[26];
    /* 0x6C */ cAttachedDynamicEmitter* mEmitters[10];
    /* 0x94 */ cAnimModel* mAnimModel;
    /* 0x98 */ cRider* mRider;
    /* 0x9C */ cFERider* mFERider;
    /* 0xA0 */ int UnknownA0;
    /* 0xA4 */ // vtable pointer (0x004881D0)
};

// Load and free the emitter type table.
void initAttachedEmitterTypes(); // descriptive name
void purgeAttachedEmitterTypes(); // descriptive name

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_ATTACHEDEMITTERFX_H */
