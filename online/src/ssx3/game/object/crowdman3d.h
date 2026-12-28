// Copied from SSX 3 (the decomp's src/object/crowdman3d.h).
#ifndef OBJECT_CROWDMAN3D_H
#define OBJECT_CROWDMAN3D_H

#include "common.h"
#include "vector.h"
#include "world/chunkresolve.h"
#include "wscript/wscriptman.h"
#include <deque>
#include <vector>

namespace ssx::online::ssx3::game {

class cReplayFramePtr;
class cMeshAnimFrame;

// One crowd instance of a block (no source name). Size 0x8.
struct tCrowd3DInstance {
    tCrowd3DInstance() { Id.m_ID = 0xFFFFFFFF; }
    bool isValid() const { return ~Id.m_ID != 0; }
    /* 0x0 */ tResourceID Id;
    /* 0x4 */ int TextureFrame; // the random flip texture it is drawn with
};

// The part of a block that a replay frame keeps (no source name). Size 0x10C.
struct tCrowd3DSectionState {
    /* 0x000 */ int NumInstances;
    /* 0x004 */ tInvalidResourceID InstanceId; // the instance whose model and materials the block uses
    /* 0x008 */ unsigned int ModelIndex; // the model resource's index; 0xFFFFFFFF when the block is free
    /* 0x00C */ std::vector<tCrowd3DInstance> Instances; // ONLINE: grows past retail's 32
};

// One of the five blocks the 3D crowd manager keeps: up to 32 instances that share an animated model, and
// the animation state they are drawn with (no source name). Size 0x1F4. Its methods are unnamed (see
// docs/unnamed_symbols.md).
class tCrowd3DBlock : public tCrowd3DSectionState {
public:
    tCrowd3DBlock() { init(); } // descriptive name
    ~tCrowd3DBlock() { purge(); } // descriptive name

    void init();                       // empties the block
    void purge();                       // frees the animation data
    void setInstance(tResourceID id);         // starts the block with its first instance
    void setupAnim();                       // builds the animation data and the material block
    void setTextureFrame(int frame);              // sets the flipping materials' texture
    void freeAnim();                       // frees the animation frames and matrices
    void removeSection(unsigned int section);   // removes the instances of a world section
    void update();                       // advances the animation
    void buildMeshMatrices();                       // builds the mesh matrices
    void render();                       // draws the instances

    // Adds an instance to a free slot, hiding it from the normal draw. Does nothing when full.
    void add(tResourceID id);
    // Takes an instance out of the block and shows it again; the last one empties the block.
    void remove(tResourceID id);

    /* 0x10C */ int NumAnimFrames;
    /* 0x110 */ int NumMaterials;
    /* 0x114 */ int NumTextures; // textures in the first flipping material's flip, 0 if none
    /* 0x118 */ tTexFlipMaterialBlockRecord MaterialBlock;
    /* 0x1DC */ float Time;
    /* 0x1E0 */ float AnimTime;
    /* 0x1E4 */ float TimeStep;
    /* 0x1E8 */ t4Matrix* AnimMats; // one per mesh of the model
    /* 0x1EC */ cMeshAnimFrame* AnimFrames; // one per animated mesh
    /* 0x1F0 */ tModelRecord* Model;
};

// The 3D crowd manager. The name is from the July 17 prototype's "!TheCrowdMan3d" assert. Size 0x9C4.
class cCrowdMan3d {
public:
    cCrowdMan3d(); // retail 0x343A68 (cGame::load calls it on its new CrowdMan3d)
    ~cCrowdMan3d();

    void reset();                      // empties all blocks
    void removeSection(unsigned int section);  // removes the instances of a world section
    void add(tResourceID id);        // adds an instance
    void remove(tResourceID id);        // removes an instance
    void update();                      // updates the used blocks
    void render();                      // draws the used blocks

    /* 0x000 */ std::deque<tCrowd3DBlock> Sections = std::deque<tCrowd3DBlock>(5); // ONLINE: grows, as Instances
};

extern cCrowdMan3d* TheCrowdMan3d;

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_CROWDMAN3D_H */
