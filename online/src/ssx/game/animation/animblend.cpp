// Copied from SSX (2000)'s decomp (animation/animblend.cpp): changed only to run in SSX Online (// ONLINE:); without the
// list of sequences, the replays and the EE's parallel instructions.
#include "common.h"
#include "animation/animblend.h"

namespace ssx::online::ssx1::game {

// Three angles (a full turn is 0x10000).
struct tAngleSet {
    short V[3];
};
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

// Blends a list of angle sets towards another, eight at a time while enough are left.
void blendAngleList(tAngleSet* angles, tAngleSet* targets, int count, float amount)
{
    int value = static_cast<int>(amount * 32768.0f);
    int most = 0x7FFF;
    int clamped = value < 0 ? 0 : (value > most ? most : value);
    unsigned short level = clamped;
    // ONLINE: one by one; the EE did eight at a time, with the same sums
    for (int i = 0; i < count; i++) {
        blendAngles(angles[i].V, targets[i].V, level);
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
            memcpy(pose->Joints, sequence->Joints, count * sizeof(tJointAngles));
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
        memcpy(pose->GraftedJoints, sequence->Joints, count * sizeof(tJointAngles));
        pose->NumGrafted++;
    }
}

// Fades the sequence in or out by a step; one that has faded out has expired.
void cSkelSequence::advanceBlend()
{
    Weight += FadeSpeed; // ONLINE: always a 60th of a second
    if (Weight >= 1.0f) {
        Weight = 1.0f;
        FadeSpeed = 0.0f;
    } else if (Weight <= 0.0f) {
        FadeSpeed = 0.0f;
        Weight = 0.0f;
        HasExpired = 1;
    }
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
    Weight = 1.0f;
}

} // namespace ssx::online::ssx1::game
