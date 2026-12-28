// Copied from SSX 3 (the decomp's src/visualfx/speedboostfx.cpp).
#include "common.h"
#include "visualfx/fxworld.h"
#include "visualfx/speedboostfx.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "eamath.h"
#include "outside.h"
#include "path/pathsys.h"
#include "render/powerupfxtoggles.h"

namespace ssx::online::ssx3::game {

cSpeedBoostFX::cSpeedBoostFX()
{
    mStreamBuf = new tSpeedBoostStreamerSeg[20];
    reset();
}

cSpeedBoostFX::~cSpeedBoostFX()
{
    if (mStreamBuf) {
        delete[] mStreamBuf;
    }
}

void cSpeedBoostFX::reset()
{
    mAlpha = 0.0f;
    mWidth = 0.0f;
    mVOffset = 0.0f;
    mCurrentTexture = 0x39;
    mSpeedBoostTrailCurrentLength = 0.0f;
    mSpeedBoostTrailNumSegs = 0;
    mSpeedBoostTrailCurrentSeg = 0;
    mLastSide = t4Vector(1.0f, 0.0f, 0.0f, 1.0f);
    mStreamBufLen = 0;
    mStreamBufHead = 0;
    int maxSegments = 0x12;
    if (ViewIndex >= 0) {
        maxSegments = 0x14;
    }
    mMaxStreamerSegments = maxSegments;
    mWasInAir = 0;
    mOnlineHands = 0;
}

// update (PSP cSpeedBoostFX::update(cRider*, eBoardTrailType)): the trail size and texture follow the boost and
// the uber state, and the streamers run from the hands, behind the hips.
void cSpeedBoostFX::update()
{
    int air = getMotionState() == MS_Air;
    int on = 0;
    if (!air && (0.0f < BoostWarp || 0.0f < SpeedBoostSec)) {
        on = 1;
    }
    if (mWasInAir && !air) {
        mStreamBufLen = 0;
        mSpeedBoostTrailCurrentLength = 0.0f;
        mSpeedBoostTrailNumSegs = 0;
    }
    mWasInAir = air;

    float scroll = 0.002f;
    if (UberState == eUS_UltraUber) {
        mCurrentTexture = 0x3D;
        scroll = 0.01f;
    } else if (0.01f < SpeedBoostSec || cPowerUpFXToggles::m_TestSpeedBoostRibbon) {
        mCurrentTexture = 0x3C;
        scroll = 0.01f;
    } else if (UberState >= eUS_SuperUberMax || cPowerUpFXToggles::m_TestRedRibbon) {
        mCurrentTexture = 0x3B;
        scroll = 0.01f;
    } else if (UberState >= eUS_SuperUberCapable || cPowerUpFXToggles::m_TestOrangeRibbon) {
        mCurrentTexture = 0x3A;
        scroll = 0.005f;
    } else {
        mCurrentTexture = 0x39;
        scroll = 0.002f;
    }

    float speed = ~Velocity;
    if (on) {
        float boost = bracket(0.0f, ps2_max(SpeedBoostSec, BoostWarp), 1.0f);
        mTrailLength = (boost * 400.0f + 400.0f) * (speed / kph2cps(120.0f));
        mWidth = (UberState == eUS_UltraUber) ? 50.0f : boost * 9.0f + 6.0f;
        mAlpha = 1.0f;
    } else {
        mTrailLength *= tickKeep(0.95f);
        mAlpha *= tickKeep(0.95f);
        mWidth *= tickKeep(0.95f);
    }

    if (cPowerUpFXToggles::m_EnableSpeedBoostStreamers) {
        // A reference bound to the returned copy: retail keeps its address in a register for the two dot
        // products below.
        const t4Vector& side = Transform.getXAxis();
        if (!tickFrame60()) {
            // the points are recorded 60 times a second
        } else if (on) {
            int prev = mStreamBufHead++;
            mStreamBufHead %= 20;
            if (mStreamBufLen < mMaxStreamerSegments) {
                mStreamBufLen++;
            }
            mStreamBuf[mStreamBufHead] = mStreamBuf[prev];
            t4Vector spread = side * 1.4f;
            for (int i = 0; i < 20; i++) {
                mStreamBuf[i].l -= spread;
                mStreamBuf[i].r += spread;
            }
        } else {
            mStreamBufLen = rateslide(mStreamBufLen, 0, 1);
            // ONLINE: they go on behind the hands as they get shorter. In the game only the newest point did, with a longer
            // and longer straight piece after it, which swung round in a spin.
            const int prev = mStreamBufHead++;
            mStreamBufHead %= 20;
            mStreamBuf[mStreamBufHead] = mStreamBuf[prev];
        }
        if (mStreamBufLen > 0) {
            // One reference per bone matrix, as in cTrickBoostFX::update (retail recomputes each address with
            // the buffer as the first addu operand).
            const t4Matrix& hipMatrix = AnimModel->SkelMatrices[HipSkelIndex];
            t4Vector hip = hipMatrix.getOffset();
            const t4Matrix& lHandMatrix = AnimModel->SkelMatrices[LHandSkelIndex];
            t4Vector lHand = lHandMatrix.getOffset();
            const t4Matrix& rHandMatrix = AnimModel->SkelMatrices[RHandSkelIndex];
            t4Vector rHand = rHandMatrix.getOffset();
            // ONLINE: which hand is on which side changes as the body turns in a spin. The game's trails then went over to
            // the other hand, right across the rider; here what is behind them changes places as well.
            const int order = lHand * side < rHand * side ? 1 : -1;
            if (mOnlineHands == -order) {
                for (int i = 0; i < 20; i++) {
                    const t4Vector l = mStreamBuf[i].l;
                    mStreamBuf[i].l = mStreamBuf[i].r;
                    mStreamBuf[i].r = l;
                }
            }
            mOnlineHands = order;
            if (order > 0) {
                mStreamBuf[mStreamBufHead].l = lHand - hip * 0.7f;
                mStreamBuf[mStreamBufHead].r = rHand - hip * 0.7f;
            } else {
                mStreamBuf[mStreamBufHead].l = rHand - hip * 0.7f;
                mStreamBuf[mStreamBufHead].r = lHand - hip * 0.7f;
            }
            mVOffset -= scroll * (speed * TICK_DT);
            if (mVOffset < 0.0f) {
                mVOffset += 1.0f;
            }
            if (mVOffset > 1.0f) {
                mVOffset -= 1.0f;
            }
        }
    }
    UpdateSpeedBoostTrail();
}

// The larger of two values, as a macro: retail evaluates each argument where it is used (no PSP counterpart).
#define SPEEDBOOST_MAX(a, b) ((a) > (b) ? (a) : (b))

// Adds this frame's sample to the trail and trims the trail to mTrailLength. While the trail is on and the rider
// moves, the newest of the 30 ring entries gets the distance from the last position and the two board corners
// furthest apart across the motion (the board's ends +-75 along it and +-17.5 across, one end pushed 150 further
// in a press), dropped onto the ground plane 10 below SurfacePos.
void cSpeedBoostFX::UpdateSpeedBoostTrail()
{
    if (0.0f < mTrailLength || 0.0f < mSpeedBoostTrailCurrentLength) {
        // ONLINE: in the air it stays on the snow where they left it. The game's went on under the board, and turned with it.
        if (0.0f < ~Velocity && getMotionState() != MS_Air) {
            tSpeedBoostTrailSeg* ring;
#ifdef SSX3_PORT
            // PORT: the trail gets a segment 60 times a second, as on the PS2, or its 30 wouldn't reach back as far;
            // in between, the newest one follows the board.
            const bool newSegment = tickFrame60() || mSpeedBoostTrailNumSegs < 2;
            if (!newSegment) {
                ring = mSpeedBoostTrail;
                mSpeedBoostTrailCurrentLength -= ring[(mSpeedBoostTrailCurrentSeg + 1) % 30].mLength;
                mSpeedBoostTrailLastPos = mPortTrailAnchor;
            } else
#endif
            if (mSpeedBoostTrailNumSegs == 30) {
                mSpeedBoostTrailCurrentLength -= mSpeedBoostTrail[(mSpeedBoostTrailCurrentSeg + 29) % 30].mLength;
                ring = mSpeedBoostTrail;
            } else {
                ring = mSpeedBoostTrail;
                mSpeedBoostTrailNumSegs++;
            }
#ifdef SSX3_PORT
            if (newSegment)
#endif
            mSpeedBoostTrailCurrentSeg = (mSpeedBoostTrailCurrentSeg + 29) % 30;
            t4Vector pos = getPosition();
            // One reference per row, as in update (retail recomputes each address with the buffer first).
            const t4Matrix& posMatrix = AnimModel->SkelMatrices[BoardChildSkelIndex];
            t4Vector boardPos = posMatrix.getOffset();
            const t4Matrix& sideMatrix = AnimModel->SkelMatrices[BoardChildSkelIndex];
            t4Vector boardSide = sideMatrix.getZAxis();
            const t4Matrix& fwdMatrix = AnimModel->SkelMatrices[BoardChildSkelIndex];
            t4Vector boardFwd = fwdMatrix.getXAxis();
            if (IsRidingFakie) {
                boardFwd = boardFwd * -1.0f;
            }
            float dist;
            if (mSpeedBoostTrailNumSegs >= 2) {
                dist = ~(pos - mSpeedBoostTrailLastPos);
            } else {
                dist = 0.0f;
            }
            mPortTrailAnchor = mSpeedBoostTrailLastPos;
            mSpeedBoostTrailLastPos = pos;
            ring[mSpeedBoostTrailCurrentSeg].mLength = 0.0f;
            ring[(mSpeedBoostTrailCurrentSeg + 1) % 30].mLength = dist;
            mSpeedBoostTrailCurrentLength += dist;
            t4Vector noseNeg = boardPos + boardFwd * 75.0f - boardSide * 17.5f;
            t4Vector nosePos = boardPos + boardFwd * 75.0f + boardSide * 17.5f;
            t4Vector tailNeg = boardPos - boardFwd * 75.0f - boardSide * 17.5f;
            t4Vector tailPos = boardPos - boardFwd * 75.0f + boardSide * 17.5f;
            float lean = 0.0f;
            if (PressMode != kPM_None) {
                tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
                if ((anim >= kAID_NoseChangeFakie && anim <= kAID_NoseBalance) || anim == kAID_TailPivotL ||
                    anim == kAID_TailPivotR) {
                    lean = 1.0f;
                } else {
                    lean = -1.0f;
                }
            }
            if (0.0f < lean) {
                tailNeg += boardFwd * 150.0f * lean;
                tailPos += boardFwd * 150.0f * lean;
            } else if (lean < 0.0f) {
                noseNeg += boardFwd * 150.0f * lean;
                nosePos += boardFwd * 150.0f * lean;
            }
            t4Vector side = Velocity % GroundNormal;
            if (side * mLastSide < 0.0f) {
                side = side * -1.0f;
            }
            mLastSide = side;
            t4Vector noseNegOff = noseNeg - SurfacePos;
            t4Vector nosePosOff = nosePos - SurfacePos;
            t4Vector tailNegOff = tailNeg - SurfacePos;
            t4Vector tailPosOff = tailPos - SurfacePos;
            float noseNegDist = noseNegOff * side;
            float nosePosDist = nosePosOff * side;
            float tailNegDist = tailNegOff * side;
            float tailPosDist = tailPosOff * side;
            float scale = 1.0f / SPEEDBOOST_MAX(EA::Math::fAbs(noseNegDist),
                                                SPEEDBOOST_MAX(EA::Math::fAbs(nosePosDist),
                                                               SPEEDBOOST_MAX(EA::Math::fAbs(tailNegDist),
                                                                              EA::Math::fAbs(tailPosDist))));
            float noseNegNorm = noseNegDist * scale;
            float nosePosNorm = nosePosDist * scale;
            float tailNegNorm = tailNegDist * scale;
            float tailPosNorm = tailPosDist * scale;
            t4Vector left;
            t4Vector right;
            if (noseNegNorm < nosePosNorm && noseNegNorm < tailNegNorm + 0.5f && noseNegNorm < tailPosNorm + 0.5f) {
                left = noseNeg - GroundNormal * (GroundNormal * noseNegOff - 10.0f);
            } else if (nosePosNorm < noseNegNorm && nosePosNorm < tailNegNorm + 0.5f && nosePosNorm < tailPosNorm + 0.5f) {
                left = nosePos - GroundNormal * (GroundNormal * nosePosOff - 10.0f);
            } else if (tailNegNorm < noseNegNorm && tailNegNorm < nosePosNorm && tailNegNorm < tailPosNorm) {
                left = tailNeg - GroundNormal * (GroundNormal * tailNegOff - 10.0f);
            } else {
                left = tailPos - GroundNormal * (GroundNormal * tailPosOff - 10.0f);
            }
            if (nosePosNorm <= noseNegNorm && tailNegNorm - 0.5f <= noseNegNorm && tailPosNorm - 0.5f <= noseNegNorm) {
                right = noseNeg - GroundNormal * (GroundNormal * noseNegOff - 10.0f);
            } else if (noseNegNorm <= nosePosNorm && tailNegNorm - 0.5f <= nosePosNorm && tailPosNorm - 0.5f <= nosePosNorm) {
                right = nosePos - GroundNormal * (GroundNormal * nosePosOff - 10.0f);
            } else if (noseNegNorm <= tailNegNorm && nosePosNorm <= tailNegNorm && tailPosNorm <= tailNegNorm) {
                right = tailNeg - GroundNormal * (GroundNormal * tailNegOff - 10.0f);
            } else {
                right = tailPos - GroundNormal * (GroundNormal * tailPosOff - 10.0f);
            }
            mSpeedBoostTrail[mSpeedBoostTrailCurrentSeg].mLeft = t3Vector(left.x, left.y, left.z);
            mSpeedBoostTrail[mSpeedBoostTrailCurrentSeg].mRight = t3Vector(right.x, right.y, right.z);
        }
    }
    int keep = 0;
    if (1.0f < mTrailLength) {
        keep = 3;
    }
    while (keep < mSpeedBoostTrailNumSegs && mTrailLength < mSpeedBoostTrailCurrentLength) {
        mSpeedBoostTrailCurrentLength -=
            mSpeedBoostTrail[(mSpeedBoostTrailCurrentSeg + mSpeedBoostTrailNumSegs - 1) % 30].mLength;
        mSpeedBoostTrailNumSegs--;
    }
}

// Fills one strip vertex (PSP name, from cPlayerIndicatorFX's beam; the alpha is scaled by 128 on the PS2).
static inline void makebxvert(tBxVertex& vert, const t4Vector& l, const tARGB& col, float u, float v)
{
    vert.r = (int)(col.R * 255.0f);
    vert.g = (int)(col.G * 255.0f);
    vert.b = (int)(col.B * 255.0f);
    vert.a = (int)(col.A * 128.0f);
    vert.one = 1.0f;
    vert.p = l;
    vert.u = u;
    vert.v = v;
}

// render (PSP cSpeedBoostFX::render(cRider*)): the two streamers from the hands, then the trail ribbon.
void cSpeedBoostFX::render()
{
    if (!mStreamBufLen) {
        return;
    }
    if (mTrailLength < 3.0f) {
        return;
    }
    if (mAlpha < 0.05f) {
        return;
    }
    if (!cPowerUpFXToggles::m_EnableSpeedBoostFX) {
        return;
    }
    // ONLINE: the strips go to the online engine, which draws them as light on top (visualfx/fxworld.h).
    tRiderEffects& to = SSXApp->Effects[getAIIndex()];
    const t4Vector step = Velocity * TICK_DT;
    // The streamers: a strip per hand. The trail below reuses their stack.
    {
        tBxVertex left[42];
        tBxVertex right[42];
        int numVerts = 0;
        float fadeScale = t4Divide(1.0f, static_cast<float>((mStreamBufLen - 1) * (mStreamBufLen - 1)));
        const t4Matrix& hipMat = AnimModel->SkelMatrices[HipSkelIndex];
        t4Vector hipOffset = hipMat.getOffset() * 0.7f;
        tARGB colour(1.0f, 1.0f, 1.0f, 1.0f);
        t4Vector l;
        t4Vector r;
        float vStep = 1.0f / static_cast<float>(mStreamBufLen);
        float fade = 0.0f;
        float v = mVOffset;
        t4Vector xAxis = Transform.getXAxis();
        t4Vector halfWidth = xAxis * (mWidth * 0.5f);
        int seg = mStreamBufHead;
        int n = 0;
        for (int i = 0; i < mStreamBufLen; i++) {
            if (seg < 0) {
                seg = 19;
            }
            colour.A = mAlpha * (1.0f - fade * fade * fadeScale);
            if (colour.A < 0.0f) {
                colour.A = 0.0f;
            }
            numVerts += 2;
            l = mStreamBuf[seg].l + hipOffset;
            r = mStreamBuf[seg].r + hipOffset;
            seg--;
            fade += 1.0f;
            makebxvert(left[n], l - halfWidth, colour, 0.0f, v);
            makebxvert(right[n], r - halfWidth, colour, 0.0f, v);
            n++;
            makebxvert(left[n], l + halfWidth, colour, 1.0f, v);
            makebxvert(right[n], r + halfWidth, colour, 1.0f, v);
            n++;
            v += vStep;
        }
        if (numVerts >= 4) {
            drawStrip(mCurrentTexture, numVerts, left, step, step * 0.7f, true, true, to);
            drawStrip(mCurrentTexture, numVerts, right, step, step * 0.7f, true, true, to);
        }
    }

    if (mSpeedBoostTrailNumSegs >= 2) {
        tBxVertex tv[60];
        float length = ps2_min(mTrailLength, mSpeedBoostTrailCurrentLength);
        float dist = 0.0f;
        int k;
        int vert = 0;
        for (k = 0; k < mSpeedBoostTrailNumSegs; k++) {
            // ONLINE: from the newest one on. The game took them as they lie in the ring, so that it went out and came back.
            int idx = (mSpeedBoostTrailCurrentSeg + k) % 30;
            dist += mSpeedBoostTrail[idx].mLength;
            float t = t4Divide(dist, length);
            float v = mVOffset + t;
            tARGB c(bracket(0.0f, bracket(0.0f, mAlpha * (1.0f - t), 1.0f), 1.0f), 1.0f, 1.0f, 1.0f);
            makebxvert(tv[vert++], t4Vector(mSpeedBoostTrail[idx].mLeft, 1.0f), c, 0.0f, v);
            makebxvert(tv[vert++], t4Vector(mSpeedBoostTrail[idx].mRight, 1.0f), c, 1.0f, v);
        }
        const t4Vector newest = getMotionState() == MS_Air ? t4Vector(0.0f, 0.0f, 0.0f, 0.0f) : step;
        drawStrip(mCurrentTexture, vert, tv, newest, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), true, true, to);
    }
}

int cPowerUpFXToggles::m_EnableSpeedBoostStreamers = 1;
int cPowerUpFXToggles::m_EnableSpeedBoostScreenBlur = 1;
float cPowerUpFXToggles::m_SpeedBoostScreenBlurMaxPercent = 0.6f;
float cPowerUpFXToggles::m_SpeedBoostScreenBlurIncreaseRate = 0.7f;
float cPowerUpFXToggles::m_SpeedBoostScreenBlurDecreaseRate = 0.5f;
float cPowerUpFXToggles::m_SpeedBoostMinSpeed = 75.0f;
float cPowerUpFXToggles::m_SpeedBoostMaxSpeed = 100.0f;
int cPowerUpFXToggles::m_MinSpeedBoostTimeBeforeBlur = 1;
int cPowerUpFXToggles::m_TestTrickBoost = 0;
int cPowerUpFXToggles::m_EnableSpeedBoostFX = 1;
int cPowerUpFXToggles::m_TestSpeedBoostRibbon = 0;
int cPowerUpFXToggles::m_TestRedRibbon = 0;
int cPowerUpFXToggles::m_TestOrangeRibbon = 0;

} // namespace ssx::online::ssx3::game
