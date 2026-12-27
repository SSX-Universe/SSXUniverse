// Copied from SSX (2000)'s decomp (animation/animbank.h): changed only to run in SSX Online (// ONLINE:), and only what plays
// clips.
#ifndef ANIMATION_ANIMBANK_H
#define ANIMATION_ANIMBANK_H

#include "animation/animblend.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

struct tAngleSet;

// Descriptive names: the banks of animations, after their files (kAnimationFiles) and what loads them. FE is for the
// front
// end, FL for the finish line, SG for the start gate; the letters in front are the rider's.
enum tAnimBank {
    kAnimBank_Common = 0,
    kAnimBank_BX = 1,
    kAnimBank_EX = 2,
    kAnimBank_FR = 3,
    kAnimBank_GenericFL = 4,
    kAnimBank_GenericSG = 5,
    kAnimBank_El2 = 6,
    kAnimBank_ElFE = 7,
    kAnimBank_ElFL = 8,
    kAnimBank_ElSG = 9,
    kAnimBank_HrFE = 10,
    kAnimBank_HrFL = 11,
    kAnimBank_HrSG = 12,
    kAnimBank_JgFE = 13,
    kAnimBank_JgFL = 14,
    kAnimBank_JgSG = 15,
    kAnimBank_JpFE = 16,
    kAnimBank_JpFL = 17,
    kAnimBank_JpSG = 18,
    kAnimBank_KrFE = 19,
    kAnimBank_KrFL = 20,
    kAnimBank_KrSG = 21,
    kAnimBank_Kr2 = 22,
    kAnimBank_MbFE = 23,
    kAnimBank_MbFL = 24,
    kAnimBank_MbSG = 25,
    kAnimBank_McFE = 26,
    kAnimBank_McFL = 27,
    kAnimBank_McSG = 28,
    kAnimBank_ZFE = 29,
    kAnimBank_ZFL = 30,
    kAnimBank_ZSG = 31,
    kAnimBank_Z2 = 32,
    kAnimBank_WarmUp = 33,
    kNumAnimBanks = 34
};

enum { kNoHoldFrame = 1000 }; // the clip plays to its end

// A clip as its bank's file describes it (size 0x2C).
struct tSequenceFrames {
    /* 0x00 */ int Unknown00; // nothing reads it
    /* 0x04 */ int DataOffset; // of its frames in the bank's data; descriptive name
    /* 0x08 */ int FrameSize;  // bytes of a frame
    /* 0x0C */ unsigned int Unknown0C0 : 5; // nothing reads it
    /* 0x0C */ unsigned int HasOffsets : 1; // each frame has a position for each joint too; not blended between frames
    /* 0x0C */ unsigned int Unknown0C6 : 1; // nothing reads it
    /* 0x0C */ unsigned int Count : 8;      // frames
    /* 0x0D */ unsigned int Children : 4;   // its clips for the parts of the model, which follow it in the bank
    /* 0x0E */ unsigned int JointCount : 5; // descriptive name
    /* 0x0F */ unsigned int PartId : 5; // the part of the model that it moves, a tModelPartId
    /* 0x0F */ unsigned int Unknown0C29 : 3; // nothing reads it
    /* 0x10 */ unsigned char EventFrames[15]; // the frame of each of the 15 events
    /* 0x1F */ char Unknown1F; // nothing reads it
    /* 0x20 */ unsigned char Sounds[12]; // one for each of the flags 3 to 14
};

// A clip in use: an entry of the pool of 150.
class tSequenceAnim {
public:
    void setChild(int index, tSequenceAnim* child) { Child[index] = child; }
    tSequenceAnim* getChild(int index) const
    {
        return Child[index];
    }

    /* 0x00 */ int Index = 0; // the clip's number in its bank
    /* 0x04 */ int Bank = 0;
    /* 0x08 */ tSequenceFrames* Frames = 0;
    /* 0x0C */ tSequenceAnim* Child[8] = {};
    /* 0x2C */ char BlendedJoints[0x84]; // a frame's blended joints
    /* 0xB0 */ char BlendedPosition[0xC]; // a frame's blended position
    /* 0xBC */ char* Data = 0; // its frames
};

// The code of a player's clip: its bank and its number there (descriptive name). A class: retail compares and copies
// it as one.
struct tClipCode {
    int bank() const { return Value & 0x3F; }
    int clip() const { return Value >> 6; }
    bool operator==(const tClipCode& code) const { return Value == code.Value; }

    unsigned short Value;
};

class cAnimBankMan;

// A sequence being played: up to three clips at once, blended.
// ONLINE: the part of cBoarderSequence and its record that playing it needs; what follows when it ends, events, replays and
// sounds are for the riding.
class cBoarderSequence : public cSkelSequence {
public:
    cBoarderSequence(cAnimBankMan* banks, int boardKind) : Banks(banks), BoardKind(boardKind) { init(); }
    ~cBoarderSequence() override;
    void reset() override;
    void init(); // descriptive: what the constructor does after its members
    bool isAtClipEnd();

    /* 0x1E4 */ int Count;
    /* 0x1E8 */ float Frames[3];
    /* 0x1F4 */ float Weights[3];
    /* 0x208 */ int HoldFrame;
    /* 0x20C */ int IsFlipped;
    /* 0x224 */ tSequenceAnim* Anims[3];
    /* 0x230 */ tClipCode LayerCodes[4]; // what each layer plays
    cAnimBankMan* Banks; // ONLINE: whose clips it plays: gAnimBankMan
    int BoardKind;       // ONLINE: the rider's
};

struct tAnimFileHeader {
    /* 0x0 */ int Type;
    /* 0x4 */ int ClipOffset;
    /* 0x8 */ int DataOffset;
    /* 0xC */ unsigned short ClipCount;
};

// One of the 34 anim banks.
class tAnimBankEntry {
public:
    tAnimBankEntry()
    {
        File = 0;
        Clips = 0;
        Data = 0;
    }
    void initClip(int index, tSequenceAnim* state);
    void setFile(tAnimFileHeader* file);

    /* 0x0 */ tAnimFileHeader* File;
    /* 0x4 */ tSequenceFrames* Clips;
    /* 0x8 */ char* Data;
};

// The animation banks and the clips in use.
class cAnimBankMan {
public:
    tSequenceAnim* createClipNode(int bank, int clip);

    /* 0x000 */ tAnimBankEntry Entries[kNumAnimBanks];
};

extern const unsigned short kPlayerClipCodes[513][3]; // each clip's codes (tClipCode), by the kind of the rider's board
extern const char* const kAnimationFiles[];

void setStateClip(cBoarderSequence* state, int layer, int clip);
void advanceClipState(cBoarderSequence* state, float weight);
void sampleClipFrame(tSequenceAnim* state, float time, char** positionOut, char** anglesOut, char** offsetsOut);

} // namespace ssx::online::ssx1::game

#endif /* ANIMATION_ANIMBANK_H */
