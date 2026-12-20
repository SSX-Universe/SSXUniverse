// Copied from SSX 3 (the decomp's src/ui/uithread.h).
#ifndef UI_UITHREAD_H
#define UI_UITHREAD_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"

namespace ssx::online::ssx3::game {

// An animation thread of a UI screen. Size 0x14, same layout as the PSP build.
class cUIThread : public cListNode {
public:
    virtual ~cUIThread();
    enum tType {
        kTHREAD_PRIMARY = 0,
        kTHREAD_NORMAL = 1,
    };

    cUIThread()
    {
        mCurrentFrameNumber = 0;
        mLastFrameNumber = 0xFFFF;
        mStopFrameNumber = 0xFFFF;
        mFrameIncrement = 1;
        mIsActive = false;
        mIsPrimary = false;
    }
    void deleteThread();
    void setFrameIncrement(signed char increment) { mFrameIncrement = increment; }
    void setCurrentFrameNumber(unsigned short frame) { mCurrentFrameNumber = frame; }
    void setLastFrameNumber(unsigned short frame) { mLastFrameNumber = frame; }
    void setStopFrameNumber(unsigned short frame) { mStopFrameNumber = frame; }
    void setActive(bool active) { mIsActive = active; }
    void setPrimary(bool primary) { mIsPrimary = primary; }
    bool isPrimary() const { return mIsPrimary; }
    bool isActive() const { return mIsActive; }
    unsigned short getCurrentFrameNumber() const { return mCurrentFrameNumber; }
    unsigned short getLastFrameNumber() const { return mLastFrameNumber; }
    unsigned short getStopFrameNumber() const { return mStopFrameNumber; }
    signed char getFrameIncrement() const { return mFrameIncrement; }

    /* 0x0C */ unsigned short mCurrentFrameNumber;
    /* 0x0E */ unsigned short mLastFrameNumber;
    /* 0x10 */ unsigned short mStopFrameNumber;
    /* 0x12 */ signed char mFrameIncrement;
    /* 0x13 */ unsigned char mIsActive : 1;
    /* 0x13 */ unsigned char mIsPrimary : 1;
};

// Inline bodies (their out-of-line copies are in inline/uithread_3A5B48).
inline cUIThread::~cUIThread()
{
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UITHREAD_H */
