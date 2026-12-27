// Copied from SSX (2000)'s decomp (ai/boarderanim.cpp): changed only to run in SSX Online (// ONLINE:). So far only how clips
// become a pose; which ones play when is with the riding.
#include "common.h"
#include "ai/boarderanim.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "math/matrix3.h"
#include "math/quat.h"

namespace ssx::online::ssx1::game {

// What updateBoarderPose hands the pose blend: a state and its layers' clips.
struct tPoseBlend {
    /* 0x00 */ cSkelSequence* State; // a cBoarderSequence
    /* 0x0C */ int Count;
    /* 0x10 */ tSequenceAnim* Entries[3];

    cBoarderSequence* sequence() const { return static_cast<cBoarderSequence*>(State); }
    void add(tSequenceAnim* clip)
    {
        Entries[Count] = clip;
        Count++;
    }
};

// Blends the clips of a layered state into one pose (the joints' angles, the extra offsets and the root's position),
// turns the root by the heading and, for a mirrored state, swaps the pose's sides.
void blendBoarderPose(tPoseBlend* blend)
{
    tJointAngles gBlendJointAngles[22]; // ONLINE: a global there
    const int count = blend->Entries[0]->Frames->JointCount;
    int mirrored = blend->sequence()->IsFlipped;
    int bytes = count * 6;
    blend->sequence()->JointCount = count;
    char* position;
    char* angles;
    char* extra;
    sampleClipFrame(blend->Entries[0], blend->sequence()->Frames[0], &position, &angles, &extra);
    blend->sequence()->Position = *ps2_ptr_cast<t3Vector*>(position);
    if (extra) {
        memcpy(blend->sequence()->Extras, extra, count * sizeof(t3Vector));
        blend->sequence()->HasExtras = 1;
    }
    memcpy(gBlendJointAngles, angles, bytes);
    float total = blend->sequence()->Weights[0];
    for (int i = 1; i < blend->Count; i++) {
        float weight = blend->sequence()->Weights[i];
        if (weight != 0.0f) {
            sampleClipFrame(blend->Entries[i], blend->sequence()->Frames[i], &position, &angles, &extra);
            float sum = weight + total;
            float inverse = 1.0f / sum;
            float kept = total * inverse;
            float added = weight * inverse;
            total = sum;
            if (extra) {
                const t3Vector* offsets = ps2_ptr_cast<const t3Vector*>(extra);
                for (int j = 0; j < count; j++) {
                    blend->sequence()->Extras[j] = added * offsets[j] + kept * blend->sequence()->Extras[j];
                }
                blend->sequence()->HasExtras = 1;
            }
            blendAngleList(ps2_ptr_cast<tAngleSet*>(gBlendJointAngles),
                           ps2_ptr_cast<tAngleSet*>(angles), count, added);
            blend->sequence()->Position = added * *ps2_ptr_cast<t3Vector*>(position) +
                                          kept * blend->sequence()->Position;
            if (weight == 1.0f) {
                break;
            }
        }
    }
    if (static_cast<int>(blend->Entries[0]->Frames->PartId) < 2) {
        float whole = EA::Math::fFloor(blend->sequence()->HeadingOffset * 2607.5945f + 0.5f);
        gBlendJointAngles[0].Z += static_cast<int>(whole) & 0x3FFF;
    }
    t4Matrix matrix(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    matrix.rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), blend->sequence()->HeadingOffset);
    blend->sequence()->Position = as3Matrix(matrix) * blend->sequence()->Position;
    if (mirrored == 1 && static_cast<int>(blend->Entries[0]->Frames->PartId) < 2) {
        tJointAngles* source = gBlendJointAngles;
        tJointAngles* to = blend->sequence()->Joints;
        to->X = source[0].X;
        blend->sequence()->Position.Vector.Y = -blend->sequence()->Position.Vector.Y;
        to->Y = -source[0].Y;
        to->Z = -0x2000 - source[0].Z;
        if (count != 1) {
            to = &blend->sequence()->Joints[1];
            to->X = -0x2000 - source[1].X;
            to->Y = source[1].Y;
            to->Z = -0x2000 - source[1].Z;
            to = &blend->sequence()->Joints[2];
            to->X = -source[2].X;
            to->Y = -source[2].Y;
            to->Z = source[2].Z;
            to = &blend->sequence()->Joints[3];
            to->X = -source[3].X;
            to->Y = -source[3].Y;
            to->Z = source[3].Z;
            to = &blend->sequence()->Joints[4];
            to->X = -source[4].X;
            to->Y = -source[4].Y;
            to->Z = source[4].Z;
            to = &blend->sequence()->Joints[5];
            to->X = -0x2000 - source[9].X;
            to->Y = -source[9].Y;
            to->Z = source[9].Z;
            to = &blend->sequence()->Joints[6];
            to->X = 0x2000 - source[10].X;
            to->Y = source[10].Y;
            to->Z = -source[10].Z;
            to = &blend->sequence()->Joints[7];
            to->X = -source[11].X;
            to->Y = -source[11].Y;
            to->Z = source[11].Z;
            to = &blend->sequence()->Joints[8];
            to->X = -source[12].X;
            to->Y = -source[12].Y;
            to->Z = source[12].Z;
            to = &blend->sequence()->Joints[9];
            to->X = -0x2000 - source[5].X;
            to->Y = -source[5].Y;
            to->Z = source[5].Z;
            to = &blend->sequence()->Joints[10];
            to->X = 0x2000 - source[6].X;
            to->Y = source[6].Y;
            to->Z = -source[6].Z;
            to = &blend->sequence()->Joints[11];
            to->X = -source[7].X;
            to->Y = -source[7].Y;
            to->Z = source[7].Z;
            to = &blend->sequence()->Joints[12];
            to->X = -source[8].X;
            to->Y = -source[8].Y;
            to->Z = source[8].Z;
            to = &blend->sequence()->Joints[13];
            to->X = 0x2000 - source[16].X;
            to->Y = source[16].Y;
            to->Z = 0x2000 - source[16].Z;
            to = &blend->sequence()->Joints[14];
            to->X = -source[17].X;
            to->Y = -source[17].Y;
            to->Z = source[17].Z;
            to = &blend->sequence()->Joints[15];
            to->X = -source[18].X;
            to->Y = -source[18].Y;
            to->Z = source[18].Z;
            to = &blend->sequence()->Joints[16];
            to->X = 0x2000 - source[13].X;
            to->Y = source[13].Y;
            to->Z = 0x2000 - source[13].Z;
            to = &blend->sequence()->Joints[17];
            to->X = -source[14].X;
            to->Y = -source[14].Y;
            to->Z = source[14].Z;
            to = &blend->sequence()->Joints[18];
            to->X = -source[15].X;
            to->Y = -source[15].Y;
            to->Z = source[15].Z;
        }
    } else {
        memcpy(blend->sequence()->Joints, gBlendJointAngles, bytes);
    }
}

// ONLINE: cAnimPlayer::setupAnimation for one sequence, all that plays in the menus.
void setupAnimation(cBoarderSequence* state, tBlendedPose* const (&poses)[17])
{
    for (tBlendedPose* pose : poses) {
        if (pose) {
            pose->clearBlend();
        }
    }
    int parts = state->Anims[0]->Frames->Children;
    int clips = state->Count;
    for (int child = 0; child < parts; child++) {
        tPoseBlend blend;
        state->HasExtras = 0;
        blend.State = state;
        blend.Count = 0;
        tBlendedPose* joint = poses[state->Anims[0]->getChild(child)->Frames->PartId];
        if (joint) {
            for (int i = 0; i < clips; i++) {
                blend.add(state->Anims[i]->getChild(child));
            }
            blendBoarderPose(&blend);
            addAnimToPose(joint, state);
        }
    }
    for (tBlendedPose* pose : poses) {
        if (pose) {
            pose->applyBlend();
        }
    }
}

} // namespace ssx::online::ssx1::game
