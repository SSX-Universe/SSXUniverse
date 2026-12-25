// Copied from SSX Tricky's decomp (ai/boardermodel.h and animation/boardermodel.h): changed only to run in SSX Online (// ONLINE:); the skeletons and how they are posed, without the models.
#ifndef RIDE_AI_BOARDERMODEL_H
#define RIDE_AI_BOARDERMODEL_H

#include "riding.h"
#include "ai/animbank.h"
#include "ai/skeleton.h"
#include "math/matrix.h"
#include "math/vector.h"

namespace ssx::online::tricky::ride {
// The joints of a rider's skeleton that the code asks for by number. Descriptive names, from what is done with each; which
// side of the body 0 and 1 are isn't known.
enum tRiderJoint {
    kRiderJoint_Spine1 = 1, // from the hips up
    kRiderJoint_Spine2 = 2,
    kRiderJoint_Spine3 = 3,
    kRiderJoint_Head = 4,
    kRiderJoint_Shoulder0 = 5,
    kRiderJoint_Elbow0 = 6,
    kRiderJoint_Wrist0 = 7,
    kRiderJoint_Hand0 = 8,
    kRiderJoint_Shoulder1 = 9,
    kRiderJoint_Elbow1 = 10,
    kRiderJoint_Wrist1 = 11,
    kRiderJoint_Hand1 = 12,
    kRiderJoint_Hip0 = 13,
    kRiderJoint_Knee0 = 14,
    kRiderJoint_Foot0 = 15,
    kRiderJoint_Hip1 = 16,
    kRiderJoint_Knee1 = 17,
    kRiderJoint_Foot1 = 18
};

// Descriptive name: a point of the model that moves with a joint.
struct tModelHotSpot {
    /* 0x0 */ t3Vector Position;
    /* 0xC */ int Joint;
};

// Descriptive names: the parts of a rider's model. Those behind the board hang on the body.
enum tModelPartId { kModelPart_Body = 0, kModelPart_Board = 1, NUM_MODEL_PARTS = 17 };

// Descriptive name: One part of a rider's model. ONLINE: its joints and hot spots, whoever they come from.
class cBoarderModelPart {
public:
    // Descriptive name: Poses the joints below a joint, whose matrix is given, down to the last.
    void poseChildren(int parent, t4Matrix* matrix);
    // Descriptive name: turns one of the part's hot spots by the matrix of its bone.
    t4Vector transformHotSpot(int index, t4Matrix* matrices);
    // Descriptive name: Poses the bones from the matrix, with the two legs bent so that the feet reach two points.
    void poseWithIK(t4Matrix* matrix, const t4Vector* foot1, const t4Vector* foot0);
    // Descriptive name: Bends a chain of two bones, given by its three joints, so that the last one reaches a target.
    void solveTwoBoneIK(int first, int middle, int last, const t4Vector* target, t4Matrix* matrices);
    // Descriptive name: Poses the joints from their parents in the parts that this part hangs on.
    void poseFromParts(cBoarderModelPart** parts);

    cBoarderSkeleton* Skeleton = 0; // the skeleton it is posed with
    t4Matrix* Matrices = 0;         // the joints' matrices
    tAnimJoint* Joints = 0;
    int NumJoints = 0;
    tModelHotSpot* HotSpots = 0;
};

// ONLINE: what a part is made from.
struct tPartJoints {
    int Id = 0;
    const tAnimJoint* Joints = 0;
    int NumJoints = 0;
    int NumMorphs = 0;
    const tModelHotSpot* HotSpots = 0;
    int NumHotSpots = 0;
};

enum { kMaxBones = 50 }; // of all parts together

// The rider's skeletons and the parts of their model.
class cBoarderModel {
public:
    cBoarderModel();
    ~cBoarderModel();
    // ONLINE: takes the joints of a rider's parts, with the places of everything scaled as setScale does.
    void load(const tPartJoints* parts, int count, t4Matrix* matrices, float scale);
    // Forgets the models and the animations.
    void reset();
    void poseBoard(t4Matrix* matrix);
    void poseBody(t4Matrix* matrix);
    // Poses the body with the legs bent so that the feet reach two points.
    void poseBodyWithIK(t4Matrix* matrix, const t4Vector* foot1, const t4Vector* foot0);
    // The position of a hot spot of a part, moved by the part's matrix.
    t4Vector transformHotSpot(int part, int index, t4Matrix* matrices);
    // Poses the parts that hang on the body and on each other, from the third on.
    void poseOtherParts();
    int getNumSkeletons() const { return NumSkeletons; }
    cBoarderSkeleton* getSkeleton(int index) { return &Skeletons[index]; }
    // The bit of a skeleton's joint in the mask of an animation (cBoarderAnim's GraftingMask), 0 without a skeleton.
    int getMask(int index, int joint) const
    {
        if (index < 0) {
            return 0;
        }
        return 1 << (Skeletons[index].FirstMaskBit + joint);
    }
    int isLoaded() const { return Loaded; }
    void createBanks(int, int) {} // ONLINE: nothing to load into

    enum { kMaxParts = NUM_MODEL_PARTS };

    int NumSkeletons;
    cBoarderSkeleton Skeletons[kMaxParts];
    cBoarderModelPart* Parts[kMaxParts]; // by their id, 0 for one the rider doesn't have
    int PartSkeletons[kMaxParts]; // the index of each part's skeleton, by the part's id, -1 for none
    t4Matrix* BoneMatrices;
    int Loaded;

private:
    cBoarderModelPart AllParts[kMaxParts];
    tAnimJoint* Joints;
    tModelHotSpot* HotSpots;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDERMODEL_H */
