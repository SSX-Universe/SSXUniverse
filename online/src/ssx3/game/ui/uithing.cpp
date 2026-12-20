// Copied from SSX 3 (the decomp's src/ui/uithing.cpp).
#include "fe/hudworld.h"
#include "ui/uiinput.h"
#include "ui/uiengine.h"
#include "ui/uiscreen.h"
#include "ui/uithread.h"
#include "ui/uianimation.h"
#include "ui/uithing.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

cUIThing::cUIThing(cUIScreen* screen, cUIThing* parent)
    : mpAnim(0), mAnimPlaybackStatus(0)
{
    mMiscData = 0;
    mColour.A = 1.0f;
    mColour.R = 1.0f;
    mColour.G = 1.0f;
    mColour.B = 1.0f;
    mAngle = t3Vector::Zero;
    mHashName = 0;
    mpEvents = 0;
    mpParent = parent;
    mPosition = t3Vector::Zero;
    mScale.x = 1.0f;
    mScale.y = 1.0f;
    mScale.z = 1.0f;
    mpScreen = screen;
    mSize = t3Vector::Zero;
    mSound[0] = 4;
    mSound[1] = 6;
}

cUIThing::~cUIThing()
{
    delete mpAnim;
}

void cUIThing::playAnimation(cUIAnimation* anim, unsigned char status, unsigned short frame, bool loop)
{
    if (mpAnim != anim)
    {
        deleteAnimation();
    }
    mAnimPlaybackStatus = status;
    mpAnim = anim;
    mpAnim->start(mAnimPlaybackStatus, frame);
}

void cUIThing::deleteAnimation()
{
    if (mpAnim)
    {
        delete mpAnim;
        mpAnim = 0;
    }
}

void cUIThing::setFrameByPercent(float percent)
{
    if (mpAnim)
    {
        float frame = mpAnim->getNumFrames() * percent;
        mpAnim->setFrameNumber(static_cast<short>(frame));
    }
}

bool cUIThing::isLastAnimFrame()
{
    if (mpAnim)
    {
        return mpAnim->isLastFrame();
    }
    return false;
}

void cUIThing::setUIData(tUIBaseObject* data)
{
    setHashName(data->mHashID);
    setDrawLayer(data->mBaseFlags & 0x1F);
    setOrientation(static_cast<tOrientation>(static_cast<int>((data->mBaseFlags & 0x40) != 0)));
    setVisible((data->mBaseFlags & 0x200) != 0);
    setWrap((data->mBaseFlags & 0x80) != 0);
    mAttr.mAnchor = portUIAnchorOfFlags(data->mBaseFlags); // PORT
    mpEvents = data->mEventAnims;
}

// Moves a position from the pivot point to the top left: the pivot bits pick top/middle/bottom (0x1, 0x4)
// and left/centre/right (0x8, 0x20).
void cUIThing::applyPivot(t3Vector* pos, const t3Vector& size)
{
    unsigned char pivot = mAttr.mPivot;
    if ((pivot & 0x1) == 0)
    {
        if (pivot & 0x4)
        {
            float height = size.y;
            pos->y -= height;
        }
        else
        {
            pos->y -= size.y * 0.5f;
        }
    }
    if ((pivot & 0x8) == 0)
    {
        if (pivot & 0x20)
        {
            pos->x -= size.x;
        }
        else
        {
            pos->x -= size.x * 0.5f;
        }
    }
}

cUIEngine* cUIThing::getEngine()
{
    return mpScreen->getEngine();
}

cUIThing* cUIThing::getObjectByHashName(unsigned int hashName)
{
    if (mHashName == hashName)
    {
        return this;
    }
    return 0;
}

unsigned short cUIThing::getKeyframerEvent(char event)
{
    if (mpEvents)
    {
        return mpEvents[event];
    }
    return 0xFFFF;
}

// Starts a thread at the event's keyframe, if the thing has that event and a screen.
bool cUIThing::playKeyframerEvent(char event)
{
    if (mpEvents)
    {
        if (mpEvents[event] != 0xFFFF && mpScreen)
        {
            mpScreen->playFrame(mpEvents[event], cUIThread::kTHREAD_NORMAL);
            return true;
        }
    }
    return false;
}

void cUIThing::update(unsigned short FrameNum)
{
    if (mpAnim)
    {
        mpAnim->updateThing(this, mAnimPlaybackStatus, FrameNum);
        mpAnim->updateFrame(mAnimPlaybackStatus);
    }
}

void cUIThing::setChannelData(unsigned short channel, float value)
{
    switch (channel) {
    case 0:
        mPosition.x = value;
        break;
    case 1:
        mPosition.y = value;
        break;
    case 9:
        mScale.x = value * (1.0f / 100.0f);
        break;
    case 10:
        mScale.y = value * (1.0f / 100.0f);
        break;
    case 3:
        mAngle.x = value * (3.14f / 180.0f);
        break;
    case 4:
        mAngle.y = value * (3.14f / 180.0f);
        break;
    case 5:
        mAngle.z = value * (3.14f / 180.0f);
        break;
    case 12:
        setPivot(static_cast<unsigned char>(value));
        break;
    case 13:
        mColour.A = value * (1.0f / 255.0f);
        break;
    case 14:
        mColour.R = value * (1.0f / 255.0f);
        break;
    case 15:
        mColour.G = value * (1.0f / 255.0f);
        break;
    case 16:
        mColour.B = value * (1.0f / 255.0f);
        break;
    case 6:
        mSize.x = value;
        break;
    case 7:
        mSize.y = value;
        break;
    }
}

// setChannelData for a keyframe packet's (channel, value) pairs.
void cUIThing::setChannelDataKCP(unsigned int numChannels, short* data)
{
    for (unsigned int i = 0; i < numChannels; i++, data += 2) {
        float value = data[1];
        switch (data[0]) {
        case 0:
            mPosition.x = value;
            break;
        case 1:
            mPosition.y = value;
            break;
        case 9:
            mScale.x = value * (1.0f / 100.0f);
            break;
        case 10:
            mScale.y = value * (1.0f / 100.0f);
            break;
        case 3:
            mAngle.x = value * (3.14f / 180.0f);
            break;
        case 4:
            mAngle.y = value * (3.14f / 180.0f);
            break;
        case 5:
            mAngle.z = value * (3.14f / 180.0f);
            break;
        case 12:
            setPivot(static_cast<unsigned char>(value));
            break;
        case 13:
            mColour.A = value * (1.0f / 255.0f);
            break;
        case 14:
            mColour.R = value * (1.0f / 255.0f);
            break;
        case 15:
            mColour.G = value * (1.0f / 255.0f);
            break;
        case 16:
            mColour.B = value * (1.0f / 255.0f);
            break;
        case 6:
            mSize.x = value;
            break;
        case 7:
            mSize.y = value;
            break;
        }
    }
}

void cUIThing::getAbsPosition(t3Vector& pos) const
{
    getPosition(pos);
    for (cUIThing* parent = mpParent; parent; parent = parent->mpParent)
    {
        t3Vector parentPos;
        parent->getPosition(parentPos);
        pos.x += parentPos.x;
        pos.y += parentPos.y;
        pos.z += parentPos.z;
    }
}

int cUIThing::getSound(char index) const
{
    return mSound[index];
}

void cUIThing::setSound(char index, int soundId)
{
    mSound[index] = soundId;
}

} // namespace ssx::online::ssx3::game
