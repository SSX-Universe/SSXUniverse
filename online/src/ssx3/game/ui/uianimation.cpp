// Copied from SSX 3 (the decomp's src/ui/uianimation.cpp).
#include "fe/hudworld.h"
#include "ui/uiinput.h"
#include "ui/uiengine.h"
#include "ui/uiscreen.h"
#include "ui/uianimation.h"
#include "ui/uithing.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

void cUIAnimationBank::setData(char* pData)
{
    mpAnimationBlock = (tUIAnimationBlock*)pData;
}

// A new cUIAnimation for the animation with this name hash, or 0 if the bank has none.
cUIAnimation* cUIAnimationBank::getAnimationByHashName(unsigned int hashName)
{
    tUIAnimation* anim = reinterpret_cast<tUIAnimation*>(mpAnimationBlock + 1);
    for (unsigned int i = 0; i < mpAnimationBlock->mNumAnims; i++) {
        if (anim->mHashID == hashName) {
            return new cUIAnimation(anim);
        }
        anim = reinterpret_cast<tUIAnimation*>(reinterpret_cast<char*>(anim) + anim->mByteSize);
    }
    return 0;
}

// The channel's value at a frame, linear between keys and held after the last one.
float cUIAnimationChannel::evalAtFrameFloat(int frame) const
{
    if (!mpAnimChan) {
        return 0.0f;
    }
    const tUIAnimKey* key = mpAnimChan->mKeys;
    int previousFrame = 0;
    int keyFrame = 0;
    float value = 0.0f;
    float previousValue = key->mValue;
    key++;
    for (unsigned int i = 1; i < mpAnimChan->mNumKeys; i++) {
        value = key->mValue;
        keyFrame += key->mFrames;
        if (keyFrame >= frame && key->mFrames != 0) {
            return (float)(frame - previousFrame) / (float)key->mFrames * (value - previousValue) + previousValue;
        }
        previousFrame = keyFrame;
        previousValue = value;
        key++;
    }
    return value;
}

unsigned short cUIAnimationChannel::getAnimChanType() const
{
    if (mpAnimChan)
    {
        return mpAnimChan->mType;
    }
    return 0;
}

void cUIAnimationChannel::setAnimChanData(tUIAnimChannel* pAnimChan)
{
    mpAnimChan = pAnimChan;
}

// Makes one channel object for each channel record that follows the header.
cUIAnimation::cUIAnimation(tUIAnimation* header)
{
    mpAnimHeader = header;
    mpAnimChannels = 0;
    mLastFrameEval = -1;
    mFrameNum = 0;
    mScreenStartFrame = 0xFFFF;
    unsigned int numChannels = header->mNumChannels;
    cUIAnimationChannel*& channels = mpAnimChannels;
    if (numChannels != 0) {
        channels = new cUIAnimationChannel[numChannels];
        char* data = reinterpret_cast<char*>(mpAnimHeader + 1);
        for (unsigned int i = 0; i < mpAnimHeader->mNumChannels; i++) {
            tUIAnimChannel* channel = reinterpret_cast<tUIAnimChannel*>(data);
            mpAnimChannels[i].setAnimChanData(channel);
            data += channel->mByteSize;
        }
    }
}

cUIAnimation::~cUIAnimation()
{
    delete[] mpAnimChannels;
}

bool cUIAnimation::isLastFrame() const
{
    return mFrameNum >= mpAnimHeader->mNumFrames;
}

short cUIAnimation::getNumFrames() const
{
    return mpAnimHeader->mNumFrames;
}

// Mode 0 also sets the screen's start frame; mode 2 plays backwards from the last frame.
void cUIAnimation::start(unsigned char mode, unsigned short FrameNum)
{
    mode &= 7;
    if (mode == 0) {
        mScreenStartFrame = FrameNum;
    }
    if (mode == 2) {
        mFrameDirection = 1;
        mFrameNum = mpAnimHeader->mNumFrames - 1;
    } else {
        mFrameDirection = 0;
        mFrameNum = 0;
    }
}

// The low 3 playback bits pick the direction (1 forwards, 2 backwards, 3 there and back);
// bit 3 loops forwards and backwards playback.
void cUIAnimation::updateFrame(unsigned char playback)
{
    if (mpAnimHeader == 0 || (playback & 7) == 0) {
        return;
    }
    switch (playback & 7) {
    case 2:
        mFrameNum--;
        if (mFrameNum < 0) {
            if (playback & 8) {
                mFrameNum = mpAnimHeader->mNumFrames - 1;
            } else {
                mFrameNum = 0;
            }
        }
        break;
    case 1:
        mFrameNum++;
        if (mFrameNum >= mpAnimHeader->mNumFrames) {
            if (!(playback & 8)) {
                mFrameNum = mpAnimHeader->mNumFrames - 1;
            } else {
                mFrameNum = 0;
            }
        }
        break;
    case 3:
        if (mFrameDirection == 0) {
            mFrameNum++;
        } else {
            mFrameNum--;
        }
        if (mFrameDirection == 0 && mFrameNum >= mpAnimHeader->mNumFrames) {
            mFrameDirection = 1;
            mFrameNum = mpAnimHeader->mNumFrames - 1;
        } else if (mFrameDirection == 1 && mFrameNum < 0) {
            mFrameDirection = 0;
            mFrameNum = 0;
        }
        break;
    }
}

// Applies the current frame to the thing. With no playback bits set, the frame follows the screen's frame
// number from the start frame on.
void cUIAnimation::updateThing(cUIThing* pThing, unsigned char playback, unsigned short FrameNum)
{
    unsigned short frame = mFrameNum;
    if ((playback & 7) == 0 && mScreenStartFrame != 0xFFFF) {
        if (FrameNum < mScreenStartFrame) {
            return;
        }
        frame = FrameNum - mScreenStartFrame;
        if (mFrameNum == frame) {
            return;
        }
        mFrameNum = frame;
    }
    if (mLastFrameEval != frame) {
        if (frame < mpAnimHeader->mNumFrames) {
            for (unsigned int i = 0; i < mpAnimHeader->mNumChannels; i++) {
                float value = mpAnimChannels[i].evalAtFrameFloat(frame);
                pThing->setChannelData(mpAnimChannels[i].getAnimChanType(), value);
            }
        }
        mLastFrameEval = frame;
    }
}

} // namespace ssx::online::ssx3::game
