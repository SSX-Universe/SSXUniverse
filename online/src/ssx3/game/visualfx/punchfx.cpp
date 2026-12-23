// Copied from SSX 3 (the decomp's src/visualfx/punchfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/punchfx.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "animation/animsequencer.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

cPunchFX::cPunchFX()
{
    reset();
}

cPunchFX::~cPunchFX()
{
}

void cPunchFX::reset()
{
    mActive = 0;
}

// While a punch lands, puts four jittered sprites by the punching hand.
void cPunchFX::update()
{
    mActive = PunchStrength > 0.0f;
    if (!mActive) {
        return;
    }

    int bone = LHandSkelIndex;
    if (Elsewhere) { // ONLINE: their own machine says which hand
        bone = ElsewherePunchesRight ? RHandSkelIndex : LHandSkelIndex;
    } else {
    bool hit = false;
    tAIAnimID bodyAnim = RiderAnim->getCurrentAnimID(kSEQR_GraftCycle);
    tAIAnimID punchAnim = RiderAnim->getCurrentAnimID(kSEQR_Graft);
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
        if (!RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1)) {
            hit = RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(0) != 0;
        }
    }
    // Unnamed punch animations: 0x146 and 0x147 whole-body, 0x143 and 0x144 on the punch sequencer.
    if (bodyAnim == kAID_PunchTSCycle || (punchAnim == kAID_PunchTS && hit)) {
        bone = IsRidingFakie ? LHandSkelIndex : RHandSkelIndex;
    } else if (bodyAnim == kAID_PunchHSCycle || (punchAnim == kAID_PunchHS && hit)) {
        bone = IsRidingFakie ? RHandSkelIndex : LHandSkelIndex;
    } else {
        mActive = 0;
    }
    }
    mRightHand = bone == RHandSkelIndex;

    if (mActive) {
        t4Matrix* boneMatrix = &AnimModel->SkelMatrices[bone];
        t4Vector position = boneMatrix->getOffset();
        t4Matrix matrix = AnimModel->SkelMatrices[bone];
        matrix.setOffset(t4Vector::Zero); // keep only the bone's rotation
        position = position + matrix * t4Vector(8.0f, 0.0f, 0.0f, 0.0f);

        for (int i = 0; i < 4; i++) {
            float spread = PunchStrength * 3.0f;
            float maxSize = PunchStrength * 15.0f + 15.0f;
            mSpritePos[i] = position
                + t4Vector(FXRand(-spread, spread), FXRand(-spread, spread), FXRand(-spread, spread), 0.0f);
            mSpriteSize[i] = FXRand(15.0f, maxSize);

            mSpriteColour[i] = tPunchColor(1.0f, FXRand(PunchStrength * 0.9f));
        }
    }
}

// Draws the four impact sprites while a punch is active..
void cPunchFX::render()
{
    if (!mActive) {
        return;
    }
    // ONLINE: for the online engine to draw, as light on top (visualfx/fxworld.h).
    for (int i = 0; i < 4; i++) {
        const tPunchColor& c = mSpriteColour[i];
        drawSprite(24, mSpritePos[i], Velocity * TICK_DT, mSpriteSize[i], c.Unknown0, c.Unknown4, SSXApp->Effects[getAIIndex()]);
    }
}

} // namespace ssx::online::ssx3::game
