// Copied from SSX 3 (the decomp's src/ui/uiinput.h).
#ifndef UI_UIINPUT_H
#define UI_UIINPUT_H

#include "fe/hudgraphics.h"

namespace ssx::online::ssx3::game {

// One pad's front-end input. The virtual order is the PSP build's, where the default bodies sit in that order.
// The defaults are inline: retail emits them, and the vtable, once (#pragma implementation in inline/uisound_1E1048).
// getPadNum is not virtual (setPadNum is slot 44 in both builds).
class cUIInput {
public:
    cUIInput() { mPadNum = 0; }
    virtual ~cUIInput() {}
    virtual bool getState(char key) const { return false; }
    virtual bool isStart() const { return false; }
    virtual bool isSelect() const { return false; }
    virtual bool isNext() const { return false; }
    virtual bool isPrevious() const { return false; }
    virtual bool isOption() const { return false; }
    virtual bool isMisc() const { return false; }
    virtual bool isNextHeld() const { return false; }
    virtual bool isPreviousHeld() const { return false; }
    virtual bool isOptionHeld() const { return false; }
    virtual bool isMiscHeld() const { return false; }
    virtual bool isNextReleased() const { return false; }
    virtual bool isPreviousReleased() const { return false; }
    virtual bool isOptionReleased() const { return false; }
    virtual bool isMiscReleased() const { return false; }
    virtual bool isUp() const { return false; }
    virtual bool isDown() const { return false; }
    virtual bool isLeft() const { return false; }
    virtual bool isRight() const { return false; }
    // Slots 21-46 in PSP declaration order; getPadNum isn't virtual (cUIState::onUpdate calls setPadNum at
    // +0x160 and isActive at +0x168, and cUIEngine::update calls update at +0x170). Parameters and results of the
    // slots no decompiled code calls are guesses from the PSP names.
    virtual bool isUpHeld() const { return false; }
    virtual bool isDownHeld() const { return false; }
    virtual bool isLeftHeld() const { return false; }
    virtual bool isRightHeld() const { return false; }
    virtual bool isRShift1() const { return false; }
    virtual bool isRShift2() const { return false; }
    virtual bool isLShift1() const { return false; }
    virtual bool isLShift2() const { return false; }
    virtual bool isRShift1Held() const { return false; }
    virtual bool isRShift2Held() const { return false; }
    virtual bool isLShift1Held() const { return false; }
    virtual bool isLShift2Held() const { return false; }
    virtual bool isCamZoom() const { return false; }
    virtual bool isCamPan() const { return false; }
    virtual bool isCamRotate() const { return false; }
    virtual float getCamZoom() const { return 0.0f; }
    virtual float getCamPan() const { return 0.0f; }
    virtual float getCamRotate() const { return 0.0f; }
    virtual void setKey(int key);
    virtual bool keyPressed() const { return false; }     // slot 40
    virtual bool getKeyReady() const { return false; }    // slot 41
    virtual int getVKey() const { return 0; }
    virtual int getAsciiKey() const { return 0; }
    virtual void setPadNum(unsigned char padNum) { mPadNum = padNum; } // slot 44 (cUIState::onUpdate)
    virtual bool isActive() { return false; }                      // slot 45
    unsigned char getPadNum() const { return mPadNum; }
    virtual void update() {}

    /* 0x0 */ int mKey;
    /* 0x4 */ unsigned char mPadNum;
    // vtable pointer at 0x8
};

inline void cUIInput::setKey(int key)
{
    mKey = key;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UIINPUT_H */
