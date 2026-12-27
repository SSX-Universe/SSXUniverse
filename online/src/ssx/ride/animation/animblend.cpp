// Copied from SSX (2000)'s decomp (animation/animblend.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include <string.h>
#include "math/vector.h"
#include "animation/animblend.h"
#include "animation/sequencenode.h"
#include "ai/sequencelist.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
int abs(int);
void blendAngles(short* item, short* target, int level);
// Three angles (a full turn is 0x10000).
struct tAngleSet {
    short V[3];
};
// Eight values of one angle, handed over as one quadword.
union tAngleRow {
    short V[8];
    tQuadWord Quad; // as passed in a register
};
// Blends eight sets of angles at once with the EE's parallel instructions.
void blendAngles8(tQuadWord* x, tQuadWord* y, tQuadWord* z, tQuadWord targetX, tQuadWord targetY,
                              tQuadWord targetZ, int level);

// The size of a number, with the EE's own instruction for it.
inline int quickAbs(int value)
{
    return value < 0 ? -value : value; // PORT
}

// Moves a set of three angles towards another the shorter way, level / 0x8000 of it: the same direction has a second
// set of angles (half a turn on the first and last, the middle one mirrored), and the nearer one is taken.
void blendAngles(short* item, short* target, int level)
{
    unsigned short amount = level;
    tAngleSet from;
    short turnX;
    short nearX;
    short farX;
    short otherX;
    short quarterX;
    short deltaX = target[0] - item[0];
    if (deltaX > 0) {
        nearX = deltaX - 0x2000;
        quarterX = 0x2000;
        if (nearX > 0) {
            farX = 0x4000 - nearX;
            otherX = 0x4000;
        } else {
            farX = deltaX;
            otherX = 0;
            nearX = -nearX;
        }
    } else {
        nearX = deltaX + 0x2000;
        quarterX = -0x2000;
        if (nearX > 0) {
            otherX = 0;
            farX = -deltaX;
        } else {
            nearX = -nearX;
            farX = deltaX + 0x4000;
            otherX = -0x4000;
        }
    }

    short sum = target[1] + item[1];
    short mirrorY;
    short nearY;
    if (sum > 0) {
        mirrorY = 0x2000 - item[1];
        nearY = target[1] - mirrorY;
    } else {
        mirrorY = -0x2000 - item[1];
        nearY = sum + 0x2000;
    }
    if (nearY < 0) {
        nearY = -nearY;
    }
    short wrapped = sum - 0x6000;
    if (wrapped < 0) {
        wrapped = -wrapped;
    }
    if (wrapped < nearY) {
        nearY = wrapped;
        mirrorY = 0x6000 - item[1];
    }

    short deltaY = target[1] - item[1];
    short farY = deltaY + 0x4000;
    if (farY < 0) {
        farY = -farY;
    }
    short otherY;
    short size = quickAbs(deltaY);
    if (size < farY) {
        farY = size;
        otherY = 0;
    } else {
        otherY = -0x4000;
    }
    size = deltaY - 0x4000;
    if (size < 0) {
        size = -size;
    }
    if (size < farY) {
        farY = size;
        otherY = 0x4000;
    }

    short deltaZ = target[2] - item[2];
    short farZ = deltaZ + 0x4000;
    if (farZ < 0) {
        farZ = -farZ;
    }
    short otherZ;
    short sizeZ = quickAbs(deltaZ);
    if (sizeZ < farZ) {
        farZ = sizeZ;
        otherZ = 0;
    } else {
        otherZ = -0x4000;
    }
    sizeZ = deltaZ - 0x4000;
    if (sizeZ < 0) {
        sizeZ = -sizeZ;
    }
    if (sizeZ < farZ) {
        farZ = sizeZ;
        otherZ = 0x4000;
    }

    short nearZ = deltaZ + 0x2000;
    if (nearZ < 0) {
        nearZ = -nearZ;
    }
    short quarterZ = deltaZ - 0x2000;
    if (quarterZ < 0) {
        quarterZ = -quarterZ;
    }
    if (quarterZ < nearZ) {
        nearZ = quarterZ;
        quarterZ = 0x2000;
    } else {
        quarterZ = -0x2000;
    }

    if (farX + farY + farZ > nearX + nearY + nearZ) {
        from.V[0] = quarterX + item[0];
        from.V[1] = mirrorY;
        from.V[2] = quarterZ + item[2];
    } else {
        from.V[1] = otherY + item[1];
        from.V[2] = otherZ + item[2];
        from.V[0] = otherX + item[0];
    }

    item[0] = from.V[0] + (((target[0] - from.V[0]) * amount) >> 15);
    item[1] = from.V[1] + (((target[1] - from.V[1]) * amount) >> 15);
    item[2] = from.V[2] + (((target[2] - from.V[2]) * amount) >> 15);
}

void blendAngles8(tQuadWord* x, tQuadWord* y, tQuadWord* z, tQuadWord targetX, tQuadWord targetY,
                              tQuadWord targetZ, int level)
{
    short item[3][8];
    short target[3][8];
    memcpy(item[0], x, 16);
    memcpy(item[1], y, 16);
    memcpy(item[2], z, 16);
    memcpy(target[0], &targetX, 16);
    memcpy(target[1], &targetY, 16);
    memcpy(target[2], &targetZ, 16);
    for (int i = 0; i < 8; i++) {
        short angles[3] = {item[0][i], item[1][i], item[2][i]};
        short towards[3] = {target[0][i], target[1][i], target[2][i]};
        blendAngles(angles, towards, level);
        for (int j = 0; j < 3; j++) item[j][i] = angles[j];
    }
    memcpy(x, item[0], 16);
    memcpy(y, item[1], 16);
    memcpy(z, item[2], 16);
}

// Blends a list of angle sets towards another, eight at a time while enough are left.
void blendAngleList(tAngleSet* angles, tAngleSet* targets, int count, float amount)
{
    int value = static_cast<int>(amount * 32768.0f);
    int most = 0x7FFF;
    int clamped = value < 0 ? 0 : (value > most ? most : value);
    unsigned short level = clamped;
    for (int i = 0; i < count; i += 8) {
        int size = count - i;
        if (size < 2) {
            for (int j = 0; j < size; j++) {
                blendAngles(angles->V, targets->V, level);
                angles++;
                targets++;
            }
        } else {
            if (size > 8) {
                size = 8;
            }
            tAngleRow x;
            tAngleRow y;
            tAngleRow z;
            tAngleRow targetX;
            tAngleRow targetY;
            tAngleRow targetZ;
            for (int j = 0; j < size; j++) {
                x.V[j] = angles[j].V[0];
                y.V[j] = angles[j].V[1];
                z.V[j] = angles[j].V[2];
                targetX.V[j] = targets[j].V[0];
                targetY.V[j] = targets[j].V[1];
                targetZ.V[j] = targets[j].V[2];
            }
            blendAngles8(&x.Quad, &y.Quad, &z.Quad, targetX.Quad, targetY.Quad, targetZ.Quad, level);
            for (int k = 0; k < size; k++) {
                angles->V[0] = x.V[k];
                angles->V[1] = y.V[k];
                angles->V[2] = z.V[k];
                angles++;
                targets++;
            }
        }
    }
}

// Forgets the sequences that were blended into the pose.
void tBlendedPose::clearBlend()
{
    tBlendedPose* pose = ps2_ptr_cast<tBlendedPose*>(this);
    pose->HasExtras = 0;
    pose->NumBlended = 0;
    pose->NumGrafted = 0;
    pose->GraftingMask = 0;
}

// Blends the joints that the last grafted sequence moves towards that sequence's.
void tBlendedPose::applyBlend()
{
    int value = static_cast<int>(GraftedWeight * 32768.0f);
    int most = 0x7FFF;
    int level = value < 0 ? 0 : (value > most ? most : value);
    unsigned short amount = level;
    if (NumGrafted) {
        unsigned int mask = GraftingMask;
        for (int i = 0; i < NumGraftedJoints; i++) {
            if (mask & 1) {
                blendAngles(&Joints[i].X, &GraftedJoints[i].X, amount);
            }
            mask >>= 1;
        }
    }
}

// A sequence whose mask has every joint is blended with those before it by their weights.
void addAnimToPose(tBlendedPose* pose, cSkelSequence* sequence)
{
    int mask = sequence->GraftingMask;
    int count = sequence->JointCount;
    float weight = sequence->Weight;
    if (~mask == 0) {
        if (pose->NumBlended == 0) {
            pose->Weight = weight;
            pose->Position = sequence->Position;
            if (sequence->HasExtras) {
                for (int i = 0; i < count; i++) {
                    pose->Extras[i].Vector.X = sequence->Extras[i].Vector.X * pose->Scale.Vector.X;
                    pose->Extras[i].Vector.Y = sequence->Extras[i].Vector.Y * pose->Scale.Vector.Y;
                    pose->Extras[i].Vector.Z = sequence->Extras[i].Vector.Z * pose->Scale.Vector.Z;
                }
                pose->HasExtras = 1;
            }
            MEM_copy(pose->Joints, sequence->Joints, count * sizeof(tJointAngles));
        } else {
            float old = pose->Weight;
            float total = weight + old;
            float inverse = 1.0f / total;
            pose->Weight = total;
            float share = weight * inverse;
            float oldShare = old * inverse;
            if (sequence->HasExtras) {
                pose->HasExtras = 1;
                for (int i = 0; i < count; i++) {
                    pose->Extras[i] = sequence->Extras[i] * share + pose->Extras[i] * oldShare;
                }
            }
            blendAngleList(ps2_ptr_cast<tAngleSet*>(pose->Joints), ps2_ptr_cast<tAngleSet*>(sequence->Joints),
                           count, share);
            pose->Position = sequence->Position * share + pose->Position * oldShare;
        }
        pose->NumBlended++;
    } else {
        pose->GraftingMask = mask;
        pose->GraftedWeight = weight;
        pose->NumGraftedJoints = count;
        MEM_copy(pose->GraftedJoints, sequence->Joints, count * sizeof(tJointAngles));
        pose->NumGrafted++;
    }
}

// PORT: how much of a 60th of a second the animations that are being updated go on by (cAnimPlayer::updateAnimation).
float gPortAnimStep = 1.0f;

// Fades the sequence in or out by a step; one that has faded out has expired.
void cSkelSequence::advanceBlend()
{
    ASSERT(FadeSpeed >= -1.0f);
    Weight += FadeSpeed * gPortAnimStep;
    if (Weight >= 1.0f) {
        Weight = 1.0f;
        FadeSpeed = 0.0f;
    } else if (Weight <= 0.0f) {
        FadeSpeed = 0.0f;
        Weight = 0.0f;
        HasExpired = 1;
    }
}

// Writes the sequence's first members to a replay, with a marker and their size.

// Reads them back.

// PORT: the ring's functions on the sequences' own members, as the pointers' places differ natively. `this` is the
// list, which begins with its two sentinels, or a node before which another goes.
static inline cSkelSequence* ringNode(void* node) { return static_cast<cSkelSequence*>(node); }
static inline class cBoarderSequence* ringLink(cSkelSequence* node) { return ps2_ptr_cast<class cBoarderSequence*>(node); }
static inline cSkelSequence* ringNext(cSkelSequence* node) { return ps2_ptr_cast<cSkelSequence*>(node->Next); }
static inline cSkelSequence* ringPrevious(cSkelSequence* node) { return ps2_ptr_cast<cSkelSequence*>(node->Previous); }

// Takes a node out of the list and resets it.
void tSequenceNode::insertBefore(tSequenceNode* other)
{
    cSkelSequence* self = ringNode(this);
    cSkelSequence* node = ringNode(other);
    node->Previous = ringLink(self);
    node->Next = self->Next;
    ringNext(self)->Previous = ringLink(node);
    self->Next = ringLink(node);
}

// Empties the list: its two end nodes point at each other.
void tSequenceNode::initList()
{
    cSkelSequence* first = ringNode(this);
    cSkelSequence* last = first + 1;
    first->Previous = 0;
    first->Next = ringLink(last);
    last->Previous = ringLink(first);
    last->Next = 0;
}

// The node at a place, counted from the list's end; 0 when there are not so many.
tSequenceNode* tSequenceNode::getNode(int index)
{
    int i = 0;
    for (cSkelSequence* node = ringNext(ringNode(this)); node != ringNode(this) + 1; node = ringNext(node)) {
        if (i == index) {
            return ps2_ptr_cast<tSequenceNode*>(node);
        }
        i++;
    }
    return 0;
}

// How many nodes the list has.
int tSequenceNode::getCount()
{
    int count = 0;
    for (cSkelSequence* node = ringNext(ringNode(this)); node != ringNode(this) + 1; node = ringNext(node)) {
        count++;
    }
    return count;
}

// Takes a node out of the list and gives it back to its pool.
void tSequenceNode::removeNode(tSequenceNode* other)
{
    cSkelSequence* node = ringNode(other);
    ringPrevious(node)->Next = node->Next;
    ringNext(node)->Previous = node->Previous;
    node->Next = 0;
    node->Previous = 0;
    node->release();
}

// Gives all nodes back to their pool.
void tSequenceNode::removeAll()
{
    cSkelSequence* node = ringNext(ringNode(this));
    while (node != ringNode(this) + 1) {
        cSkelSequence* next = ringNext(node);
        node->release();
        node = next;
    }
    initList();
}

// Sets the sequence to its state before it plays.
void cSkelSequence::reset()
{
    IsLooping = 0;
    FrameRateFactor = 1.0f;
    GraftingMask = 0xFFFFFFFF;
    HasExpired = 0;
    IsPlaying = 0;
    HasExtras = 0;
    FadeSpeed = 0.0f;
    HeadingOffset = 0;
    Previous = 0;
    Next = 0;
    JointCount = 0;
    ASSERT(this);
    Weight = 1.0f;
}

// Empty here: only the players' sequences come from a pool.
void cSkelSequence::release()
{
}

// This file's copy of the order of joints in animation/riderload (kUnusedJointOrder). Nothing in the program refers to it.
extern const int kUnusedJointOrder2[22] = { 0, 1, 2, 3, 4, 9, 10, 11, 12, 5, 6, 7, 8, 16, 17, 18, 13, 14, 15 };
} // namespace ssx::online::ssx1::ride
