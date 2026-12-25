// Copied from SSX Tricky's decomp (ai/animbank.h): changed only to run in SSX Online (// ONLINE:).
#ifndef AI_ANIMBANK_H
#define AI_ANIMBANK_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// Descriptive names, in this struct and the next: an animation as its bank's file describes it. A rider's animation is made
// of one for each part of the model, its children.
struct tSequenceFrames {
    enum { kNone = 0xFFFF };

    /* 0x00 */ int NameHash;
    /* 0x04 */ int FirstTrack; // the index of its first track in the bank's TrackOffsets
    /* 0x08 */ char PartId; // the part of the model it is for
    /* 0x09 */ unsigned char ChildCount;
    /* 0x0A */ unsigned short Count; // of the frames
    /* 0x0C */ unsigned short Marks[4]; // frames where something happens in the animation, kNone for none
    /* 0x14 */ unsigned short SoundFrames[4]; // the frames at which the sounds start, kNone for none
    /* 0x1C */ unsigned short Sounds[4]; // the sounds the animation plays
};

// Descriptive name: the mask of an animation that moves every joint of the rider.
#define ALL_JOINTS 0xFFFFFFFF

// What an animation does with a joint; the rest of the bits aren't known.
enum tAnimJointFlag {
    kJoint_PositionTracks = 1, // three tracks for its position
    kJoint_AngleTracks = 2,    // three tracks for its angles
    kJoint_FixedPosition = 4,  // without tracks: it stays at StartPosition
    kJoint_FixedAngles = 8,    // without tracks: it keeps StartAngles
    kJoint_Position = kJoint_PositionTracks | kJoint_FixedPosition,
    kJoint_Angles = kJoint_AngleTracks | kJoint_FixedAngles
};

// A joint of a skeleton. Size 0x54.
struct tAnimJoint {
    /* 0x00 */ char Name[0x10]; // SSX 3's name (mName); nothing reads it
    /* 0x10 */ short ParentPartId; // the model part its parent is in, -1 for none
    /* 0x12 */ short ParentJoint; // its parent's number in that part, -1 for none
    /* 0x14 */ unsigned short Flags; // tAnimJointFlag
    /* 0x16 */ short MirrorJoint; // the joint it takes the tracks of when the animation is played mirrored
    /* 0x18 */ t3Vector StartPosition;
    /* 0x24 */ t3Vector StartAngles;
    // How to mirror the joint: angles * MirrorAngleFactors + MirrorAngleOffsets, position * MirrorPositionFactors.
    /* 0x30 */ t3Vector MirrorAngleOffsets;
    /* 0x3C */ t3Vector MirrorAngleFactors;
    /* 0x48 */ t3Vector MirrorPositionFactors;
};

// Descriptive names, in this class and the next: a track of an animation, one number that changes over time.
struct tAnimTrack {
    /* 0x0 */ const char* Data;

    // The track's value at a time, in frames.
    float getValue(float time);
    // The value of one part of a track, in frames from the part's start.
    float getSegmentValue(const unsigned char* data, float time);
};

// An animation that plays.
class tSequenceAnim {
public:
    tSequenceAnim();
    // Points the animation at its frames and tracks.
    void setData(tSequenceFrames* frames, char* trackOffsets, char* trackData);
    // Finds the tracks of each joint, or of each morph target if there are no joints.
    void setupTracks(const tAnimJoint* joints, int count);
    // Deletes the animation and its children.
    void destroy();

    /* 0x000 */ int AnimIndex;
    /* 0x004 */ int BankIndex;
    /* 0x008 */ tSequenceFrames* Frames;
    /* 0x00C */ tSequenceAnim* Children[8];
    /* 0x02C */ int JointTracks[30]; // the index in Tracks of each joint's first one
    /* 0x0A4 */ char* Tracks[128]; // each read as a tAnimTrack
    // The bank's, until setupTracks has used them.
    /* 0x2A4 */ char* TrackOffsets;
    /* 0x2A8 */ char* TrackData;
};

// Descriptive names, from here to the end of the file: what a bank's file (.afl) starts with.
struct tAnimFileHeader {
    /* 0x00 */ short Unknown00; // nothing reads it
    /* 0x02 */ short Count; // of the animations, whose tSequenceFrames follow
    /* 0x04 */ int TrackOffsets; // where the two parts start in the file
    /* 0x08 */ int TrackData;
};

// Says which animation: its bank and its number there.
struct tAnimKey {
    void operator=(tAnimKey other)
    {
        Bank = other.Bank;
        Anim = other.Anim;
    }
    bool operator==(tAnimKey other) const { return Bank == other.Bank && Anim == other.Anim; }
    bool operator!=(tAnimKey other) const { return Bank != other.Bank || Anim != other.Anim; }

    /* 0x00 */ unsigned short Bank;
    /* 0x02 */ unsigned short Anim;
};
extern const tAnimKey kAnimIDInvalid; // in animation/skelsequence

// One bank of animations. ONLINE: its file has been read, unpacked and looked over before (../standing.cpp).
class tAnimBankEntry {
public:
    tAnimBankEntry()
    {
        Header = 0;
        Records = 0;
        TrackOffsets = 0;
        TrackData = 0;
    }
    // Makes the object that plays an animation of the bank.
    tSequenceAnim* createAnim(int anim);
    // Finds the parts of a loaded bank.
    void setData(char* data);

    /* 0x04 */ tAnimFileHeader* Header;
    /* 0x08 */ tSequenceFrames* Records;
    /* 0x0C */ char* TrackOffsets; // ints: where each track starts in TrackData
    /* 0x10 */ char* TrackData;
};

// Finds the animations in the banks. ONLINE: there is one bank, the front end's, and one of these for each who stands there.
class cAnimBankMan {
public:
    // Which animation has this name, kAnimIDInvalid for none. ONLINE: straight from the bank, not from the table of every name.
    tAnimKey getKey(const char* name);
    // Makes the object that plays an animation, with one for each of its children.
    tSequenceAnim* createAnim(tAnimKey key);

    tAnimBankEntry Entry;
};

} // namespace ssx::online::tricky::game

#endif
