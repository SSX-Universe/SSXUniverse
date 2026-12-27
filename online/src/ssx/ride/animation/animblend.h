// Copied from SSX (2000)'s decomp (animation/animblend.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_ANIMATION_ANIMBLEND_H
#define RIDE1_ANIMATION_ANIMBLEND_H

#include "riding.h"
#include "math/vector.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name (the real one isn't known): what animation/animblend has that other units use.


// One joint's three angles, as a clip's frames hold them (descriptive names).
struct tJointAngles {
    short X;
    short Y;
    short Z;
};

// The base of an animation sequence (size 0x1D4; SSX Tricky's name, its members differ): what it blends and where it
// is in its list.
// The animation player's sequences are cBoarderSequence (animation/animbank.h); the sentinels of its list and the
// rider model's two lists are this class itself. The calls retail makes directly are written qualified.
struct cSkelSequence {
    cSkelSequence(); // in line (ai/sequencelist.h)
    virtual void release();                                  // empty here
    virtual void reset();                                    // resets the state
    void advanceBlend();
    /* 0x000 */ int StateSize; // the replay keeps the first 0x30 bytes
    /* 0x004 */ int StateMarker;
    /* 0x008 */ float Weight;
    /* 0x00C */ float FadeSpeed;
    /* 0x010 */ float FrameRateFactor;
    /* 0x014 */ float HeadingOffset;
    /* 0x018 */ unsigned int GraftingMask;
    /* 0x01C */ char JointCount;
    /* 0x020 */ int IsLooping;
    /* 0x024 */ int HasExpired;
    /* 0x028 */ int IsPlaying;    // descriptive name: set when a clip starts; the nodes at a list's ends have 0
    /* 0x02C */ int HasExtras; // descriptive name
    /* 0x030 */ class cBoarderSequence* Previous; // descriptive name
    /* 0x034 */ class cBoarderSequence* Next;     // descriptive name
    /* 0x038 */ tJointAngles Joints[22];          // descriptive name: the pose the sequence blends to
    /* 0x0BC */ t3Vector Extras[22];              // descriptive name: the joints' offsets
    /* 0x1C4 */ t3Vector Position;                // descriptive name: the root's
};

struct tPartSequences; // animation/boardermodel.h

// The pose of a part of a rider's model, blended from the sequences being played (0x250 bytes; descriptive names).
struct tBlendedPose {
    tBlendedPose(); // in line where a rider's model is made (ai/boarder)
    void clearBlend();
    void applyBlend(); // mixes in what the last grafted sequence gave
    void setSequences(tPartSequences* sequences) { Sequences = sequences; }

    /* 0x000 */ char Unknown000[8];            // nothing reads it
    /* 0x008 */ tJointAngles Joints[22];
    /* 0x08C */ t3Vector Extras[22];           // the joints' offsets, times the scale
    /* 0x194 */ tJointAngles GraftedJoints[22]; // of a sequence that only moves some of the joints
    /* 0x218 */ int NumBlended;                // how many sequences are in it
    /* 0x21C */ int NumGrafted;                // how many gave GraftedJoints; only the last one counts
    /* 0x220 */ unsigned int GraftingMask;     // the joints that the grafted sequence moves
    /* 0x224 */ float Weight;                  // the sequences' weights added up
    /* 0x228 */ int NumGraftedJoints;
    /* 0x22C */ float GraftedWeight;
    /* 0x230 */ t3Vector Position;             // the root's
    /* 0x23C */ int HasExtras;
    /* 0x240 */ t3Vector Scale;
    /* 0x24C */ tPartSequences* Sequences;
};

// Adds a sequence to a pose with its weight; one that only moves some of the joints is kept for applyBlend.
void addAnimToPose(tBlendedPose* pose, cSkelSequence* sequence);

// Blends one list of angles towards another (animation/animblend; tAngleSet is defined there).
struct tAngleSet;
void blendAngleList(tAngleSet* angles, tAngleSet* targets, int count, float amount);
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_ANIMATION_ANIMBLEND_H */
