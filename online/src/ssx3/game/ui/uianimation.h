// Copied from SSX 3 (the decomp's src/ui/uianimation.h).
#ifndef UI_UIANIMATION_H
#define UI_UIANIMATION_H

#include "fe/hudgraphics.h"

namespace ssx::online::ssx3::game {

// A UI keyframe animation. Only the members decompiled so far are declared.
class cUIThing;

// An animation's header in the file. Only what decompiled code uses is declared.
struct tUIAnimation {
    /* 0x0 */ unsigned short mTag;
    /* 0x2 */ unsigned short mNumFrames;
    /* 0x4 */ unsigned int mNumChannels;
    /* 0x8 */ unsigned int mHashID;
    /* 0xC */ unsigned int mByteSize; // the next animation in the block starts this far on
};

// The animation file: this header, then the animations (PSP layout).
struct tUIAnimationBlock {
    /* 0x0 */ unsigned int mNumAnims;
};

class cUIAnimationChannel;

// The vtable pointer follows 0x10 bytes of members. Names from the PSP build.
class cUIAnimation {
public:
    cUIAnimation(tUIAnimation* header);
    cUIAnimation();
    virtual ~cUIAnimation();
    void start(unsigned char mode, unsigned short FrameNum);
    void updateThing(cUIThing* pThing, unsigned char playback, unsigned short FrameNum);
    void updateFrame(unsigned char playback);
    bool isLastFrame() const;
    short getNumFrames() const;
    unsigned int getHashName() const;
    void setFrameNumber(short frame) { mFrameNum = frame; }

    /* 0x00 */ tUIAnimation* mpAnimHeader;
    /* 0x04 */ cUIAnimationChannel* mpAnimChannels;
    /* 0x08 */ short mLastFrameEval;
    /* 0x0A */ short mFrameNum;
    /* 0x0C */ unsigned short mScreenStartFrame;
    /* 0x0E */ char mFrameDirection;
    // vtable pointer at 0x10
};

// One key of an animation channel: how many frames after the previous key it comes, and its value.
struct tUIAnimKey {
    /* 0x0 */ unsigned short mFrames;
    /* 0x2 */ short mValue;
};

// A channel's data in the animation file. Only the members used by decompiled code are declared.
class tUIAnimChannel {
public:
    /* 0x0 */ unsigned short mTag;
    /* 0x2 */ unsigned short mType;
    /* 0x4 */ unsigned short mByteSize; // the next channel starts this far on
    /* 0x6 */ unsigned short mNumKeys;
    /* 0x8 */ tUIAnimKey mKeys[1]; // mNumKeys of them
};

class cUIEngine;

// The loaded UI animations. Only the members used by decompiled code are declared.
class cUIAnimationBank {
public:
    void setData(char* pData);
    cUIAnimation* getAnimationByHashName(unsigned int hashName);

    /* 0x0 */ tUIAnimationBlock* mpAnimationBlock;
    /* 0x4 */ cUIEngine* mpEngine;
};

class cUIAnimationChannel {
public:
    cUIAnimationChannel() : mpAnimChan(0) {}
    ~cUIAnimationChannel() {}
    unsigned short getAnimChanType() const;
    float evalAtFrameFloat(int frame) const;

    /* 0x000 */ tUIAnimChannel* mpAnimChan;
    
    void setAnimChanData(tUIAnimChannel* pAnimChan);
};

// Inline bodies (their out-of-line copies are in inline/uianimation_3A4778).
inline cUIAnimation::cUIAnimation()
{
}

inline unsigned int cUIAnimation::getHashName() const
{
    return mpAnimHeader->mHashID;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UIANIMATION_H */
