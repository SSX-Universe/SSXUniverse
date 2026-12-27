// Copied from SSX (2000)'s decomp (animation/boardermodel.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_ANIMATION_BOARDERMODEL_H
#define RIDE1_ANIMATION_BOARDERMODEL_H

#include "riding.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "animation/animblend.h"

#include <vector>

namespace ssx::online::ssx1::ride {
// The model of a rider: its parts at each distance, their poses and their files. SSX Tricky's classes (its
// animation/boardermodel, ai/boardermodel and render/charmodel) in this game's layout; where Tricky's own names are
// descriptive, so are these. Descriptive file name (the real one isn't known).

struct cBoarderModel;

// The parts of a rider's model, by the number their files give them; the names are those of the models
// (kRiderModelFiles). Those behind the board hang on the body.
enum tModelPartId {
    kModelPart_Body = 0,
    kModelPart_Board = 1,
    kModelPart_Head = 2,
    kModelPart_Gloves = 3,
    kModelPart_EliseHair = 7,
    kModelPart_KaoriHair = 11,
    kModelPart_KaoriPack = 12,
    kModelPart_ZoeHair = 15,
    kModelPart_ZoeSweater = 16,
    NUM_MODEL_PARTS = 17
};

// A bone's matrix, as the model's code moves it about (render/graphicsman.h).
struct tDrawMatrix {
    t4vect Rows[4];
};

// ONLINE: what of a model's header (tMdfModelHeader) the skeleton needs.
struct tMdfModelHeader {
    int NumBones = 0;
    int NumHotSpots = 0;
    int PartId = 0; // a tModelPartId
};

struct tModelBone {
    /* 0x00 */ char Unknown00[0x10]; // nothing reads it
    /* 0x10 */ short Part;           // which part the parent bone is in, a tModelPartId
    /* 0x12 */ short Parent;         // -1 for the first
    /* 0x14 */ t3Vector Position;
};

// A point of a part and the bone it follows: the board has the two that the feet stand on.
struct tHotSpot {
    float x;
    float y;
    float z;
    int Bone;
};

// One part of a rider's model.
struct cBoarderModelPart {
    t4Vector transformHotSpot(int index, const t4Matrix* matrices);
    void poseBones(cBoarderModel* model);

    const tBlendedPose* Pose = 0;
    bool IsBlended = false; // the part's bones are placed by the animation
    tDrawMatrix* Matrices = 0; // a bone each
    tMdfModelHeader Header;
    std::vector<tModelBone> Bones;
    std::vector<tHotSpot> HotSpots;
};

// The list of the animations that move a part: the nodes at its two ends (0x3A8 bytes; as ai/sequencelist.h's list).
struct tPartSequences {
    tPartSequences(); // in line; ai/boarder defines it
    cSkelSequence First;
    cSkelSequence Last;
};

// The rider's model object. ONLINE: one version of it, and only its bones: the engine draws it.
struct cBoarderModel {
    cBoarderModel(); // in line in the rider's constructor; ai/boarder defines it
    void reset();
    t4Vector transformHotSpot(int mesh, int index, const t4Matrix* matrices);
    void setScale(float scale);
    void setMatrixData(t4Matrix* data);
    void poseMeshes(int first); // poses the parts from this one on
    void linkPoses();
    void poseBoard(const t4Matrix* matrix);
    void poseBody(const t4Matrix* matrix);
    // Poses the body with the legs bent so that the feet reach two points.
    void poseRider(const t4Matrix* matrix, const t4Vector* first, const t4Vector* second);
    void resetPoses();
    void applyPoseBlends();
    // ONLINE: cAsyncBdrLoad::buildBoarder (animation/riderload) for a race: its parts, the body first and the board second, in
    // the game's order, then their matrices and the rider's size.
    void load(const std::vector<cBoarderModelPart>& parts, t4Matrix* matrices, float scale);

    tPartSequences Sequences[NUM_MODEL_PARTS];
    tBlendedPose Poses[NUM_MODEL_PARTS];
    int InUse;
    std::vector<cBoarderModelPart> Parts;
    int MeshParts[NUM_MODEL_PARTS];  // the part's id of each of Parts, -1 for none
    int PartMeshes[NUM_MODEL_PARTS]; // where each part's id is in Parts, -1 for none
    int NumParts; // how many of the parts have a pose of their own
    t3vect Scale;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_ANIMATION_BOARDERMODEL_H */
