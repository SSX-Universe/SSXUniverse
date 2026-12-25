// Copied from SSX Tricky's decomp (ai/boardermodel.h): changed only to run in SSX Online (// ONLINE:).
#ifndef AI_BOARDERMODEL_H
#define AI_BOARDERMODEL_H

#include "common.h"
#include "math/vector.h"
#include "ai/animbank.h"

namespace ssx::online::tricky::game {
// One of the skeletons the rider's animations move. All the names of this class and the next are descriptive.
class cBoarderSkeleton {
public:
    cBoarderSkeleton() : Scale(1.0f), PartId(-1), FirstMaskBit(0) {}
    // Removes all animations from the blend.
    void reset();
    // Adds an animation to the blend; mask has a bit for each joint it may move.
    void addAnim(tSequenceAnim* anim, float frame, float weight, float heading, bool isMirrored, int mask);
    // Mixes the animations into the joints, or into the morph targets without a skeleton.
    void mixAnimations();
    // Adds up the weights that the animations give the morph targets.
    void mixMorphs();
    // Mixes the animations into the angles and positions of the joints.
    void mixJoints();
    int getNumJoints() { return Joints ? NumJoints : 0; }
    // The first joint, which the rider turns about.
    t3Vector getMiddle() const { return JointPositions[0]; }
    void clearJointAngles() { memset(JointAngles, 0, sizeof(JointAngles)); }

    enum { kMaxJoints = 22, kMaxMorphs = 30, kMaxAnims = 10 };

    /* 0x000 */ t3Vector JointAngles[kMaxJoints];
    /* 0x108 */ t3Vector JointPositions[kMaxJoints];
    /* 0x210 */ float MorphWeights[kMaxMorphs];
    /* 0x288 */ int HasMorphWeights;
    // The animations that move the skeleton in this frame.
    /* 0x28C */ int NumAnims;
    /* 0x290 */ tSequenceAnim* Anims[kMaxAnims];
    /* 0x2B8 */ float AnimFrames[kMaxAnims];
    /* 0x2E0 */ float AnimWeights[kMaxAnims];
    /* 0x308 */ float AnimHeadings[kMaxAnims]; // how far each one turns the rider, in radians
    /* 0x330 */ bool AnimMirrored[kMaxAnims];
    /* 0x358 */ int AnimMasks[kMaxAnims]; // the joints each one moves, a bit each
    /* 0x380 */ float Scale; // of the joints' positions
    /* 0x384 */ int PartId; // the model part it poses; it takes the animations made for that part
    /* 0x388 */ tAnimJoint* Joints; // 0 for a skeleton that only has morph targets
    /* 0x38C */ int NumJoints; // of the joints or of the morph targets
    /* 0x390 */ int FirstMaskBit; // the bit of its first joint in AnimMasks
};

} // namespace ssx::online::tricky::game

#endif /* AI_BOARDERMODEL_H */
