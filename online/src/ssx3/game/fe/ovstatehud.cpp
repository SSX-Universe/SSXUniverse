// Copied from SSX 3 (the decomp's src/fe/ovstatehud.cpp).
#include "fe/ovstatehud.h"

#include "bx/hashname.h"
#include "confman/cfm_sav.h"
#include "confman/cmfe.h"
#include "eamath.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// PSP fe/ovstatehud.cpp (July 17 has the file too): the text-picture line helpers, cOVStateHUD1P (create, update,
// events, 2D render, the text, time and multi-line text renderers) and cBXLoadIndicator. The HUD's deferred
// constructors, destructors and render helpers are inline/ovstatehud_21CBA0.

// Cuts the line at each "@name" into runs of text and pictures, measures them and sets the line's size.
void splitTextPictLine(tTextPictLine* line)
{
    cFont* font = line->pFont;
    font->setScale(line->fontScaleBase);
    int count = 0;
    tTextPictElemSpec* elems = line->elems;
    elems[0].width = 0.0f;
    line->numElems = 0;
    elems[0].text = line->text;
    float maxHeight = elems[0].width;
    float width = maxHeight;
    tRect rect;
    unsigned short* p = line->text;
    while (*p) {
        if (*p == '@') {
            *p = 0;
            p++;
            if (*elems[count].text) {
                elems[count].width = font->textExtent(elems[count].text, &rect, true);
                width += elems[count].width;
            }
            count++;
            char name[32];
            char* d = name;
            while (1) {
                if (*p != ' ' && *p != 0) {
                    *d++ = *p++;
                } else {
                    break;
                }
            }
            *d = 0;
            unsigned int hash = GetHashValue32(name);
            const tHUDPictureDB* pict = 0;
            for (const tHUDPictureDB* entry = HUDWorld->TextPictDB; entry->ident; entry++) {
                if (entry->ident == hash) {
                    pict = entry;
                    break;
                }
            }
            elems[count].pict = pict;
            elems[count].width = pict->size.x;
            width += elems[count].width;
            count++;
            if (maxHeight < pict->size.y) {
                maxHeight = pict->size.y;
            }
            elems[count].text = p;
            elems[count].width = 0.0f;
            if (*p) {
                p++;
            }
        } else {
            p++;
        }
    }
    if (*elems[count].text) {
        elems[count].width = font->textExtent(elems[count].text, &rect, false);
        width += elems[count].width;
        count++;
    }
    line->numElems = count;
    float textHeight = font->getMaxCharHeight() * line->fontScaleBase.y;
    line->width = width;
    line->height = ps2_max(textHeight, maxHeight); // g++ max operator
    line->fontOffsetY = (line->height - textHeight) * 0.5f;
}

// The narrow-string overload: the text is widened as it is copied.
void makeTextPictLine(tTextPictLine* line, const char* text, cFont* font, const t2Vector& fontScale)
{
    strcpy(line->text, text);
    line->pFont = font;
    line->fontScaleBase = fontScale;
    splitTextPictLine(line);
}

void makeTextPictLine(tTextPictLine* line, const unsigned short* text, cFont* font, const t2Vector& fontScale) {
    strcpy(line->text, text);
    line->pFont = font;
    line->fontScaleBase = fontScale;
    splitTextPictLine(line);
}

// A picture's texture id, read whole through a call (DevvyDont's texOf), not narrowed to the halfword it is stored in.
static inline int pictTexture(const tHUDPictureDB* pict)
{
    return pict->texID;
}

void drawTextPictLine(tTextPictLine* line, t2Vector pos, const t2Vector& scale, const tARGB& colour, int alignX,
                      int alignY)
{
    if (line->numElems) {
        float alpha = colour.A;
        tARGB saved = line->pFont->ShadowColor;
        tARGB shadow = saved;
        t2Vector fontScale;
        float scaleX = scale.x;
        fontScale.x = line->fontScaleBase.x * scaleX;
        fontScale.y = line->fontScaleBase.y * scale.y;
        shadow.A *= alpha;
        line->pFont->setScale(fontScale);
        line->pFont->Color = colour;
        line->pFont->ShadowColor = shadow;
        if (alignX == 0) {
            float axisScale = scale.x;
            pos.x -= line->width * axisScale * 0.5f;
        } else if (alignX > 0) {
            float axisScale = scale.x;
            pos.x -= line->width * axisScale;
        }
        if (alignY == 0) {
            float axisScale = scale.y;
            pos.y -= line->height * axisScale * 0.5f;
        } else if (alignY > 0) {
            float axisScale = scale.y;
            pos.y -= line->height * axisScale;
        }
        float fontY = line->fontOffsetY * scale.y;
        float midY = pos.y + line->height * scale.y * 0.5f;
        tBxVertex verts[4];
        for (int i = 0; i < 4; i++) {
            verts[i].a = static_cast<int>(colour.A * 128.0f);
            verts[i].r = static_cast<int>(colour.R * 128.0f);
            verts[i].g = static_cast<int>(colour.G * 128.0f);
            verts[i].b = static_cast<int>(colour.B * 128.0f);
            verts[i].one = 1.0f;
        }
        tTextPictElemSpec* elem = line->elems;
        for (int i = 0; i < line->numElems; i++, elem++) {
            if ((i ^ 1) & 1) {
                if (*elem->text) {
                    line->pFont->text(pos.x, pos.y + fontY, elem->text);
                    float advanceScale = scale.x;
                    pos.x += elem->width * advanceScale;
                }
            } else {
                const tHUDPictureDB* pict = elem->pict;
                t2Vector size(pict->size.x * scale.x, pict->size.y * scale.y);
                float top = midY - size.y * 0.5f;
                float bottom = top + size.y;
                verts[0].u = pict->uv0.x;
                verts[0].v = pict->uv0.y;
                verts[1].u = pict->uv1.x;
                verts[1].v = pict->uv0.y;
                verts[2].u = pict->uv0.x;
                verts[2].v = pict->uv1.y;
                verts[3].u = pict->uv1.x;
                verts[3].v = pict->uv1.y;
                verts[0].p = t4Vector(pos.x, top, 0.0f, 1.0f);
                verts[1].p = t4Vector(pos.x + size.x, top, 0.0f, 1.0f);
                verts[2].p = t4Vector(pos.x, bottom, 0.0f, 1.0f);
                verts[3].p = t4Vector(pos.x + size.x, bottom, 0.0f, 1.0f);
                HUDWorld->Graphics.SetTexture(pictTexture(pict), 0);
                HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
                pos.x += size.x;
            }
        }
        line->pFont->ShadowColor = saved;
        line->pFont->setScale(t2Vector(1.0f, 1.0f));
    }
}

cOVStateHUD1P::cOVStateHUD1P(cUIEngine* engine, int unknown) : cUIState(engine), mbHideHUD(0), mHideHUDOV(0)
{
}

const char* kpUberSuperLetters = "UBERSUPER";
const char* kpRecoverHelpLine = "RECOVER = @square";
const char* kpMinuteSeparator = ":";
const char* kpSecondMark = "'";
const char* kpBigRadioFirstLine = "EA RADIO BIG";

// The engine's texture element of the given name.
static inline cTextureElement* findElement(cUIEngine* engine, const char* name)
{
    return engine->getElement(GetHashValue32(name));
}

// A gauge of 23-pixel middle segments between 54 pixels of end pieces: the segment count (rounded, at least
// one) and the scale that makes them fit the element's height.
static inline void setupVertBar(cOVStateHUD1P::tBarConfig& bar, const float& height)
{
    float extra = height - 54.0f;
    if (extra > 23.0f) {
        bar.numMidSegments = static_cast<int>(extra * (1.0f / 23.0f));
        if ((static_cast<float>(bar.numMidSegments) + 0.5f) * 23.0f < extra) {
            bar.numMidSegments++;
        }
    } else {
        bar.numMidSegments = 1;
    }
    bar.partScale = height / (static_cast<float>(bar.numMidSegments) * 23.0f + 54.0f);
}

// Sets up the HUD: the text pictures' textures, the timers, both riders' panels, the fonts and textures, the
// gauge sizes, the time divider for the language and the help lines.
void cOVStateHUD1P::onCreateScreen()
{
    for (tHUDPictureDB* pict = HUDWorld->TextPictDB; pict->ident; pict++) {
        cTextureElement* elem = mpEngine->mTextureBank.getElementByHashname(pict->texHashID);
        pict->texID = elem->mSourceShape;
        pict->uv0 = t2Vector(elem->mLeft, elem->mTop);
        pict->uv1 = t2Vector(elem->mRight, elem->mBottom);
    }
    mEventStateHFX = 80;
    mLastSongNameHashId = 0xF0000000;
    mTimeAlertAnimFrame = -1.0f;
    mEventStateFrame = -1.0f;
    mEventStateData = 0;
    mBigRadioAnimFrame = -1.0f;
    mBigRadioBkgdAnimFrame = 0;
    mBigRadioTextAnimFrame = 0;
    mBigRadioTextLinesNum = 0;
    mBigRadioTextLineSongIndexMax = 0;
    mMessageFrame = 0;
    mRenderFlags = 0;
    for (int i = 0; i < 2; i++) {
        mRiderInfo[i].currRank = -1;
        mRiderInfo[i].rider = -1;
        mRiderInfo[i].playerID = -1;
        mRiderInfo[i].rankAnimFrame = 1.0f;
        mRiderInfo[i].rankGlowFrame = -1.0f;
        mRiderInfo[i].uberGlowColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
        mRiderInfo[i].uberGlowFrame = -1.0f;
        mRiderInfo[i].uberSpinFrame = 0.5f;
        mRiderInfo[i].lastPotentialTrickLevel = -1;
        mRiderInfo[i].potentialTrickLevelChangeAnimFrame = -1.0f;
        mRiderInfo[i].beatPointChallenge = 0;
        mRiderInfo[i].pointChallengeSuccessAnimFrame = -1.0f;
        mRiderInfo[i].renderFilterMask = 0;
        mRiderInfo[i].renderAddMask = 0;
        mRiderInfo[i].renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_None;
        mRiderInfo[i].pointOffset = 0;
    }
    for (int i = 0; i < 3; i++) {
        mSlopeStylePlaceInfo[i].aiIndex = -1;
    }
    mRiderInfo[0].playerID = 0; // ONLINE: there is one
    mRiderInfo[0].rider = 0;
    tRect screen(0.0f, 0.0f, 640.0f, 480.0f);
    {
        t2Vector pos;
        t2Vector size;
        t2Vector scale;
        HUDWorld->Layout->HUD1P[52].getPos(pos);
        pos.x = HUDWorld->Layout->HUD1P[52].px; // PORT: moved when it is drawn, as the picture's shape can change
        HUDWorld->Layout->HUD1P[52].getSize(size, 0);
        HUDWorld->Layout->HUD1P[52].getScale(scale);
        size.x *= scale.x;
        size.y *= scale.y;
        t2Vector out;
        out.x = 1.0f;
        out.y = 1.0f;
        scale = out;
        calcElemPos(out, pos, size, scale, HUDWorld->Layout->HUD1P[52].pivotX, HUDWorld->Layout->HUD1P[52].pivotY, 0);
        tRect rect(out.x, out.y, size.x, size.y);
        mRiderInfo[0].riderPart.layout(screen, rect);
        mRiderInfo[1].riderPart.layout(screen, rect);
    }
    mpFEFont = HUDWorld->FEFont;
    mpHUDFont = HUDWorld->HUDFont;
    mpCountdownElements[3] = findElement(mpEngine, "nm3w");
    mpCountdownElements[2] = findElement(mpEngine, "nm2w");
    mpCountdownElements[1] = findElement(mpEngine, "nm1w");
    mpCountdownElements[0] = findElement(mpEngine, "go");
    mpSwitchElem = findElement(mpEngine, "switch");
    for (int i = 0; i < 26; i++) {
        mpGenTexElem[i] = mpEngine->mTextureBank.getElementByHashname(kHUDTextureNames[i]);
    }
    mGlow.mSourceShape = HUDWorld->GlowTexture;
    mGlow.mHashID = 0xDEEDDEED;
    mpNumWhite[0] = findElement(mpEngine, "nm1w");
    mpNumWhite[1] = findElement(mpEngine, "nm2w");
    mpNumWhite[2] = findElement(mpEngine, "nm3w");
    mpNumWhite[3] = findElement(mpEngine, "nm4w");
    mpNumWhite[4] = findElement(mpEngine, "nm5w");
    mpNumWhite[5] = findElement(mpEngine, "nm6w");
    mpNumOrdinal[0] = findElement(mpEngine, "st_w");
    mpNumOrdinal[1] = findElement(mpEngine, "nd_w");
    mpNumOrdinal[2] = findElement(mpEngine, "rd_w");
    mpNumOrdinal[3] = findElement(mpEngine, "th_w");
    mpNumSlash = findElement(mpEngine, "slash");
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 3; j++) {
            mpBoostElem[i][j] = mpEngine->mTextureBank.getElementByHashname(kBoostGaugePieceNames[i][j]);
        }
    }
    mpSphereElem = findElement(mpEngine, "Sphere");
    {
    t2Vector size;
    HUDWorld->Layout->HUD1P[4].getSize(size, 0);
    setupVertBar(mBoostMeterConfig[0], size.y);
    HUDWorld->Layout->HUD1P[54].getSize(size, 0);
    mWipeoutMeterConfig1P.numMidSegments = 1;
    mWipeoutMeterConfig1P.partScale = 1.0f;
    size.x -= 23.0f;
    if (size.x - 18.0f < 0.0f) {
        mWipeoutMeterConfig1P.numMidSegments = 0;
        mWipeoutMeterConfig1P.partScale = size.x * (1.0f / 18.0f);
    }
    }
    switch (HUDWorld->Options.iLanguage) {
    case 0:
    case 2:
        mpTimeDivider = kpMinuteSeparator;
        break;
    case 1:
    case 3:
        mpTimeDivider = kpSecondMark;
        break;
    }
    mTimeSeparatorWidth = mpHUDFont->textExtent(1.0f, 1.0f, mpTimeDivider, 0, false);
    mTimeValueWidth = mpHUDFont->textExtent(1.0f, 1.0f, "00", 0, false);
    mTimePrefixWidth = mpHUDFont->textExtent(1.0f, 1.0f, "-", 0, false);
    mDigitOneOffsetX = (mTimeValueWidth - mpHUDFont->textExtent(1.0f, 1.0f, "11", 0, false)) * 0.25f;
    mTimeHour = 0;
    mTimeMin = 0;
    mTimeSec = 0;
    mTimeSecFrac = 0;
    makeTextPictLine(&mTextRecoverHelp, kpRecoverHelpLine, mpFEFont, gHelpLineFontScale);
}

// Advances a looping animation frame (PSP inline).
static inline void updateAnimPlayCycle(float& frame, float rate, float max)
{
    frame += rate;
    while (frame > max) {
        frame -= max;
    }
}

// Advances a one-shot animation frame; false (and -1) once it has finished (PSP inline).
static inline bool updateAnimPlayOnce(float& frame, float rate, float max)
{
    if (frame >= max) {
        frame = -1.0f;
        return false;
    }
    frame += rate;
    if (frame > max) {
        frame = max;
    }
    return true;
}

// Per frame (PSP name): picks the HUD parts the game mode, mission and options show, runs the big radio box,
// slopestyle places, timer and message animations, then each local rider's place, uber, trick level and point
// challenge state.
void cOVStateHUD1P::onUpdate()
{
    t2Vector zero;
    t2Vector scale;
    t2Vector small;
    mRenderFlags = HUDWorld->Layout->EventHUDElem[cBENewRaceInterface::newRace.cGameEvent] | (mRenderFlags & 0x70000);
    // ONLINE: scores of earlier heats and point targets are left out, as is what there is to do for opponents but places.
    // ONLINE: nor the score, a trick's points or its combo in a time challenge, as SSX Tricky has it.
    if (HUDWorld->Race.NoPoints) {
        mRenderFlags &= ~0x4000402;
    }
    int mode = cBENewRaceInterface::newRace.cGameMode;
    if (HUDWorld->Race.NumberOfRidersAllocated < 2) {
        mRenderFlags &= ~1;
    }
    int timer = 0;
    if (mode != 4) {
        tAIState state = HUDWorld->Race.getAIState();
        if (state != AIS_EndRace) {
            timer = 1;
            if (state != AIS_Race) {
                mRenderFlags &= ~1;
            }
        } else {
            mRenderFlags &= ~0x30;
        }
    }
    if (mRenderFlags & 0x10000) {
        float frame = mBigRadioAnimFrame;
        float lineHeight = 0.0f;
        if (frame < 0.0f) {
            mBigRadioAnimFrame = 0.0f;
            mBigRadioBkgdAnimFrame = 0.0f;
            mBigRadioTextAnimFrame = 0.0f;
            mBigRadioTextLinesNum = 0;
            mBigRadioTextLineSongIndexMax = 0;
            zero.x = 0.0f;
            zero.y = 0.0f;
            float width = 0.0f;
            float height = 0.0f;
            HUDWorld->Layout->HUD1P[60].getScale(scale);
            mpHUDFont->setScale(scale);
            small.x = scale.x * cfm_sav::FE_HUD_BigRadio_kBigRadioInfoTextScaleMult;
            small.y = scale.y * cfm_sav::FE_HUD_BigRadio_kBigRadioInfoTextScaleMult;
            mpFEFont->setScale(small);
            mpHUDFont->setShadowOffset(zero);
            mpFEFont->setShadowOffset(zero);
            lineHeight = mpFEFont->getMaxCharHeight() * scale.y * cfm_sav::FE_HUD_BigRadio_kBigRadioInfoTextScaleMult;
            strcpy(mBigRadioText[mBigRadioTextLinesNum].text, kpBigRadioFirstLine);
            mBigRadioText[mBigRadioTextLinesNum].width =
                mpHUDFont->textExtent(mBigRadioText[mBigRadioTextLinesNum].text, 0, false);
            if (width < mBigRadioText[mBigRadioTextLinesNum].width) {
                width = mBigRadioText[mBigRadioTextLinesNum].width;
            }
            height = mBigRadioText[mBigRadioTextLinesNum].height = cfm_sav::FE_HUD_BigRadio_kBigRadioTextHeaderHeight;
            mBigRadioTextLinesNum++;
            const char* title = HUDWorld->Song.Name;
            do {
                title = mpFEFont->textSmartLimit(title, 300.0f, mBigRadioText[mBigRadioTextLinesNum].text, 0x60);
                mBigRadioText[mBigRadioTextLinesNum].width =
                    mpFEFont->textExtent(mBigRadioText[mBigRadioTextLinesNum].text, 0, false);
                if (width < mBigRadioText[mBigRadioTextLinesNum].width) {
                    width = mBigRadioText[mBigRadioTextLinesNum].width;
                }
                mBigRadioText[mBigRadioTextLinesNum].height = lineHeight;
                height += mBigRadioText[mBigRadioTextLinesNum].height;
                mBigRadioTextLinesNum++;
            } while (title && mBigRadioTextLinesNum < 3); // ONLINE: there is room for two, and the rest
            mBigRadioTextLineSongIndexMax = mBigRadioTextLinesNum - 1;
            height += cfm_sav::FE_HUD_BigRadio_kBigRadioTextBreakLineHeight;
            mBigRadioText[mBigRadioTextLineSongIndexMax].height += cfm_sav::FE_HUD_BigRadio_kBigRadioTextBreakLineHeight;
            strcpy(mBigRadioText[mBigRadioTextLinesNum].text, HUDWorld->Song.Artist);
            mBigRadioText[mBigRadioTextLinesNum].width =
                mpFEFont->textExtent(mBigRadioText[mBigRadioTextLinesNum].text, 0, false);
            if (width < mBigRadioText[mBigRadioTextLinesNum].width) {
                width = mBigRadioText[mBigRadioTextLinesNum].width;
            }
            mBigRadioText[mBigRadioTextLinesNum].height = lineHeight;
            height += mBigRadioText[mBigRadioTextLinesNum].height;
            mBigRadioTextLinesNum++;
            strcpy(mBigRadioText[mBigRadioTextLinesNum].text, HUDWorld->Song.Album);
            mBigRadioText[mBigRadioTextLinesNum].width =
                mpFEFont->textExtent(mBigRadioText[mBigRadioTextLinesNum].text, 0, false);
            if (width < mBigRadioText[mBigRadioTextLinesNum].width) {
                width = mBigRadioText[mBigRadioTextLinesNum].width;
            }
            mBigRadioText[mBigRadioTextLinesNum].height = lineHeight;
            height += mBigRadioText[mBigRadioTextLinesNum++].height;
            small.x = 2.0f;
            small.y = 2.0f;
            mBigRadioBkgdSize.x = width + 40.0f;
            mBigRadioBkgdSize.y = height + 28.00471306f;
            mpHUDFont->setScale(t2Vector(1.0f, 1.0f));
            mpFEFont->setScale(t2Vector(1.0f, 1.0f));
            mpHUDFont->setShadowOffset(small);
            mpFEFont->setShadowOffset(small);
        } else {
            frame = mBigRadioAnimFrame += 1.0f / 60.0f;
            if (frame < 0.400000006f) {
                mBigRadioTextAnimFrame = 0.0f;
                mBigRadioBkgdAnimFrame = frame * 2.5f;
            } else if (frame < 0.8000000119f) {
                mBigRadioBkgdAnimFrame = 1.0f;
                mBigRadioTextAnimFrame = (frame - 0.400000006f) * 2.5f;
            } else if (frame < 7.199999809f) {
                mBigRadioBkgdAnimFrame = 1.0f;
                mBigRadioTextAnimFrame = 1.0f;
            } else if (frame < 7.599999905f) {
                mBigRadioBkgdAnimFrame = 1.0f;
                mBigRadioTextAnimFrame = 1.0f - (frame - 7.199999809f) * 2.5f;
            } else if (frame < 8.0f) {
                mBigRadioTextAnimFrame = 0.0f;
                mBigRadioBkgdAnimFrame = 1.0f - (frame - 7.599999905f) * 2.5f;
            } else {
                mLastSongNameHashId = 0xF0000000;
                mRenderFlags &= ~0x10000;
                mBigRadioAnimFrame = -1.0f;
                mBigRadioBkgdAnimFrame = 0.0f;
                mBigRadioTextAnimFrame = 0.0f;
                mBigRadioTextLinesNum = 0;
                mBigRadioTextLineSongIndexMax = 0;
            }
        }
    }

    if (mRenderFlags & 0x10) {
        // ONLINE: the three best of everybody in the event, as SSX Online ranks them; the player's place has their name
        HUDWorld->Layout->HUD1P[23].getScale(zero);
        mpHUDFont->setScale(zero);
        mMaxScoreTextWidth = 0.0f;
        for (signed char i = 0; i < 3; i++) {
            const tHUDPlace& place = HUDWorld->Places[i];
            mSlopeStylePlaceInfo[i].aiIndex = i < HUDWorld->NumPlaces && place.Me ? 0 : -1;
            if (i < HUDWorld->NumPlaces) {
                sprintf(mSlopeStylePlaceInfo[i].scoreText, "%d", place.Points);
            } else {
                mSlopeStylePlaceInfo[i].scoreText[0] = 0;
            }
            float width = mSlopeStylePlaceInfo[i].scoreOffsetX = mpHUDFont->textExtent(mSlopeStylePlaceInfo[i].scoreText, 0, false);
            if (mMaxScoreTextWidth < width) {
                mMaxScoreTextWidth = width;
            }
        }
        for (signed char i = 0; i < 3; i++) {
            mSlopeStylePlaceInfo[i].scoreOffsetX = mMaxScoreTextWidth - mSlopeStylePlaceInfo[i].scoreOffsetX;
        }
    }

    // ONLINE: missions are left out; nothing here has them yet.
    if (mEventStateHFX != 0x50 && !updateAnimPlayOnce(mEventStateFrame, 1.0f / 60.0f, 1.0f)) {
        mEventStateFrame = 0.0f;
        mEventStateHFX = 0x50;
    }
    if ((mRenderFlags & 0x20000) && !updateAnimPlayOnce(mMessageFrame, 0.003333485685f, 1.0f)) {
        mMessage[0] = 0;
        mRenderFlags &= ~0x20000;
    }

    if (timer) {
        mRenderFlags |= 4;
        int ticks;
        // ONLINE: the event's limit is the style's (gameModeMan->uiTimeLimit, in ticks)
        ticks = HUDWorld->Race.getEventTimerTick();
        bool countDown = HUDWorld->Race.TimeLimitTicks > 0;
        if (countDown) {
            ticks = HUDWorld->Race.TimeLimitTicks - ticks;
        }
        if (ticks <= 0) {
            mTimeHour = 0;
            mTimeMin = 0;
            mTimeSec = 0;
            mTimeSecFrac = 0;
        } else {
            float secs = ticks * 0.01666666754f;
            int whole = static_cast<int>(secs);
            if (!(mRenderFlags & 8)) {
                mTimeSecFrac = 0;
                if (countDown) {
                    if (ticks - whole * 60 > 0) {
                        whole++;
                    }
                }
            } else {
                mTimeSecFrac = static_cast<int>((secs - whole) * 100.0f);
            }
            if (port_time_milliseconds()) { // PORT: the part of the second in thousandths, in every race
                // ONLINE: it is known exactly
                const int ms = countDown ? HUDWorld->Race.TimeLimitTicks * 50 / 3 - HUDWorld->Race.TimeMs : HUDWorld->Race.TimeMs;
                whole = ms / 1000;
                mTimeSecFrac = ms % 1000;
            }
            mTimeHour = whole / 3600;
            whole %= 3600;
            mTimeMin = whole / 60;
            mTimeSec = whole % 60;
        }
        if (countDown && ticks < 601) {
            if (ticks > 0) {
                if (mTimeAlertAnimFrame < 0.0f) {
                    mTimeAlertAnimFrame = 0.0f;
                } else {
                    updateAnimPlayCycle(mTimeAlertAnimFrame, 1.0f / 60.0f, 1.0f);
                }
            } else {
                mTimeAlertAnimFrame = 0.5f;
            }
        } else {
            mTimeAlertAnimFrame = -1.0f;
        }
    }
    bool lowDetail = false;
    tBEOptionDB options = HUDWorld->Options;
    if (options.iHUDDetail == 1) {
        lowDetail = true;
        mRenderFlags &= 0xF8EF7FBF;
        if (!(mRenderFlags & 0x2000)) {
            mRenderFlags &= ~0x4000;
        }
    }
    if (HUDWorld->Race.isRaceFinished()) {
        mRenderFlags &= 0x170000;
    }

    for (int i = 0; i < 2; i++) {
        tHUDRiderInfo& info = mRiderInfo[i];
        info.renderFilterMask = 0;
        info.renderAddMask = 0;
        info.pointOffset = 0;
        info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_None;
        if (info.rider < 0) {
            break;
        }
        cHUDRider* rider = HUDWorld->Race.getRider(info.rider);
        if (mode != 4 && rider->isPastFinishLine()) {
            if (rider->getDidNotFinish()) {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_EventOutOfTime;
            } else {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_EventComplete;
            }
            info.renderFilterMask = ~0x100000;
            continue;
        }
        cHUDMetrix* metrix = rider->getMetrix();
        if (mRenderFlags & 0x100000) {
            if ((mRenderFlags & 4) &&
                (metrix->hasActiveHUDfx(kHFX_CheckpointTime) || metrix->hasActiveHUDfx(kHFX_SplitTime) ||
                 metrix->hasActiveHUDfx(kHFX_SplitPoints))) {
                info.renderFilterMask |= 0x100000;
            } else if (metrix->hasActiveHUDfx(kHFX_WrongWay)) {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_WrongWay;
            } else if ((mRenderFlags & 0x4000) && metrix->hasActiveHUDfx(kHFX_EarnMonsterTrick)) {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_MonsterTrick;
            } else if (metrix->hasActiveHUDfx(kHFX_Frag)) {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_Frag;
            }
        }
        if (metrix->hasActiveHUDfx(kHFX_EarnCollectible)) {
            info.renderAddMask |= 0x80;
            info.renderFilterMask |= 0x8400031;
            if (info.renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_None ||
                info.renderCenterAreaDisplay >= tHUDRiderInfo::keRenderCenterAreaDisplay_WrongWay) {
                info.renderCenterAreaDisplay = tHUDRiderInfo::keRenderCenterAreaDisplay_EarnCollectible;
            }
        }
        if (metrix->hasActiveHUDfx(kHFX_WipeoutRecover) || metrix->hasActiveHUDfx(kHFX_EarnWipeoutRecover)) {
            info.renderFilterMask |= 0x4000;
        }
        if (mRenderFlags & 1) {
            bool first = rider->RaceRanking == 0;
            if (info.currRank >= 0) {
                if (info.rankAnimFrame >= 0.0f) {
                    updateAnimPlayOnce(info.rankAnimFrame, first ? 0.02645688877f : 0.1484171599f, 1.0f);
                }
                if (info.currRank != rider->RaceRanking) {
                    info.rankAnimFrame = 0.0f;
                }
            }
            info.currRank = rider->RaceRanking;
            if (first) {
                if (info.rankGlowFrame >= 0.0f) {
                    updateAnimPlayCycle(info.rankGlowFrame, 0.02678215876f, 2.0f);
                } else {
                    info.rankGlowFrame = 0.0f;
                }
            } else {
                info.rankGlowFrame = -1.0f;
            }
        } else if (info.currRank >= 0) {
            info.rankAnimFrame = -1.0f;
            info.currRank = -1;
            info.rankGlowFrame = -1.0f;
        }

        cHUDFX* fx = metrix->getHUDfx(kHFX_UberState);
        if (!fx->isFree()) {
            if (fx->Data < 5) {
                info.uberGlowColour = kUberGlowColourLevel1;
            } else if (fx->Data < 10) {
                info.uberGlowColour = kUberGlowColourLevel2;
            } else if (fx->Data == 10) {
                info.uberGlowColour = kUberGlowColourLevel3;
            } else {
                info.uberGlowColour = kUberGlowColourLevel4;
            }
            float percent = fx->getAnimPercent();
            if (percent == 1.0f) {
                info.uberGlowFrame = -1.0f;
            } else {
                if (info.uberGlowFrame < 0.0f) {
                    info.uberGlowFrame = 1.0f;
                } else {
                    updateAnimPlayCycle(info.uberGlowFrame,
                                        0.03333333507f / ((1.0f - percent) * 0.9104143977f + cfm_sav::FE_HUD_Boost_kUberGlowCycleMin), 2.0f);
                }
                if (!metrix->hasActiveHUDfx(kHFX_TrickName) && !metrix->hasActiveHUDfx(kHFX_EarnWipeoutRecover) &&
                    !metrix->hasActiveHUDfx(kHFX_WipeoutRecover)) {
                    info.renderAddMask |= 0x2000000;
                }
            }
        } else {
            info.uberGlowFrame = -1.0f;
        }
        fx = metrix->getHUDfx(kHFX_AirUber);
        if (!fx->isFree()) {
            if (info.uberSpinFrame < 0.0f) {
                info.uberSpinFrame = 0.5f;
            } else {
                updateAnimPlayCycle(info.uberSpinFrame, 0.0879163444f, 1.0f);
            }
        } else {
            info.uberSpinFrame = -1.0f;
        }
        fx = metrix->getHUDfx(kHFX_PotentialPoints);
        if (!fx->isFree()) {
            int level = fx->Data;
            if (info.potentialTrickLevelChangeAnimFrame >= 0.0f) {
                updateAnimPlayOnce(info.potentialTrickLevelChangeAnimFrame, 0.02083333395f, 1.0f);
            }
            if (info.lastPotentialTrickLevel >= 0 && info.lastPotentialTrickLevel != level) {
                info.potentialTrickLevelChangeAnimFrame = 0.0f;
            }
            info.lastPotentialTrickLevel = level;
        } else if (info.lastPotentialTrickLevel >= 0) {
            info.potentialTrickLevelChangeAnimFrame = -1.0f;
            info.lastPotentialTrickLevel = -1;
        }
        if (lowDetail) {
            info.renderAddMask &= 0xF8EF7FBF;
        }
    }
    if (mEventStateHFX != 0x50) {
        mRenderFlags &= ~0x100000;
    }
    HUDWorld->TrackerShown = (static_cast<int>(mRenderFlags) >> 6) & 1;
}

// The HUD's events (numbers have no names): hiding the HUD, the current song title, the event state, the on-screen
// message and the network status line.
int cOVStateHUD1P::handleEvent(int event, void* data)
{
    switch (event) {
    case 0:
        mbHideHUD = 1;
        break;
    case 1:
        mbHideHUD = 0;
        break;
    case 2:
        mHideHUDOV = 0;
        break;
    case 3:
        mHideHUDOV++;
        break;
    case 4:
        if (mHideHUDOV > 0) {
            mHideHUDOV--;
        }
        break;
    case 12:
        mRenderFlags |= 0x20000;
        mMessageFrame = 0.0f;
        strcpy(mMessage, (const unsigned short*)data);
        break;
    case 13:
        mMessage[0] = 0;
        mMessageFrame = 0.0f;
        mRenderFlags &= ~0x20000;
        break;
    case 5: {
        mRenderFlags &= ~0x10000;
        const char* title = HUDWorld->Song.Name;
        unsigned int hash = 0xF0000000;
        if (title && title[0]) {
            mRenderFlags |= 0x10000;
            hash = GetHashValue32(title);
        }
        if (!(mRenderFlags & 0x10000) || hash != mLastSongNameHashId) {
            mLastSongNameHashId = hash;
            mBigRadioAnimFrame = -1.0f;
            mBigRadioTextAnimFrame = 0.0f;
            mBigRadioTextLinesNum = 0;
            mBigRadioTextLineSongIndexMax = 0;
            mBigRadioBkgdAnimFrame = 0.0f;
        }
        break;
    }
    case 6:
        mEventStateData = 0;
        mEventStateFrame = 0.0f;
        mEventStateHFX = 8;
        break;
    case 7:
        mRenderFlags &= 0xFFBDC3FF;
        mEventStateHFX = 80;
        mEventStateFrame = 0.0f;
        mMessageFrame = 0.0f;
        mMessage[0] = 0;
        break;
    }
    return 0;
}

// Small .sdata constants: the combo count's scale (2.0, 2.4), its offset (0, -1) and the combo icons' gaps. They are
// single floats (4-byte aligned between the format strings; a struct would be aligned to 8).
const float kComboCountScaleX = 2.0f;
const float kComboCountScaleY = 2.4f;
const float kComboCountOffsetX = 0.0f;
const float kComboCountOffsetY = -1.0f;
const float kComboIconGap = -4.0f;
const float kComboSingleIconGap = -16.0f;

// A pop in size: 1 plus a sine wave of the given size that dies away as t goes from 0 to 1.
static inline float popScale(float t, float amount)
{
    return cSinCosTable::gSinCosTable[static_cast<int>(t * 12.566371f * (256.0f / EA::Math::kPi)) & 0x1FF] * amount *
               (1.0f - t * t) +
           1.0f;
}

// Blends two colours by k.
static inline void blendColour(tARGB& out, const tARGB& from, const tARGB& to, float k)
{
    out.A = from.A + (to.A - from.A) * k;
    out.R = from.R + (to.R - from.R) * k;
    out.G = from.G + (to.G - from.G) * k;
    out.B = from.B + (to.B - from.B) * k;
}

// Draws the HUD (PSP name): the message boxes, then each local rider's HUD fx, gauges and mission lines, then the
// countdown, network timers and clock.
// 94.73%: same behaviour as retail (audited 2026-12-16); register allocation, stack slots and tail merging differ
// (docs/problematic_functions.md).
void cOVStateHUD1P::onRender2D()
{
    t2Vector one;
    tARGB shadow;
    shadow.A = 1.0f;
    shadow.R = 0.0f;
    shadow.G = 0.0f;
    shadow.B = 0.0f;
    one.x = 1.0f;
    one.y = 1.0f;
    HUDWorld->Graphics.PushDrawState();
    HUDWorld->Graphics.PushView();
    *HUDWorld->Graphics.CurrentDrawState() = sDrawState::s_defaultDrawState;
    HUDWorld->Graphics.SetView(t4Matrix::Identity);
    HUDWorld->Graphics.SetViewportOrthographic(0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, true, false);
    int numViews = 1; // ONLINE: no split screen
    const tHUDDef* defs = HUDWorld->Layout->HUD1P;
    const tBarConfig* uberBar = &mBoostMeterConfig[0];
    const tBarConfig* wipeoutBar = &mWipeoutMeterConfig1P;
    if (mRenderFlags & 0x20000) {
        tRect box;
        renderMultiText(mpFEFont, defs, kHUD_Message, mMessage, 0, &box);
        box.X -= 5.0f;
        box.W += 10.0f;
        box.Y -= 5.0f;
        box.H += 10.0f;
        tARGB colour = kMessageBkgdColour;
        t2Vector pos(box.X, box.Y);
        t2Vector size(box.W, box.H);
        HUDWorld->Graphics.SetDrawLayer(defs[kHUD_Message].layer - 1);
        renderQuad(pos, size, one, colour);
    }
    if (!mHideHUDOV && (mRenderFlags & 0x10000) && mBigRadioAnimFrame > 0.0f) {
        renderBigRadio(defs, numViews == 1);
    }
    int hideAll = HUDWorld->Options.iHUDDetail == 2;
    if (mbHideHUD || mHideHUDOV) {
        HUDWorld->Graphics.PopDrawState();
        HUDWorld->Graphics.PopView();
        return;
    }

    mpFEFont->ShadowColor = shadow;
    mpFEFont->setShadowOffset(t2Vector(2.0f, 2.0f));
    mpHUDFont->ShadowColor = shadow;
    mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
    mpHUDFont->setScale(one);
    for (signed char i = 0; i < 2; i++) {
        tHUDRiderInfo* info = &mRiderInfo[i];
        if (info->rider < 0) {
            break;
        }
        int letter = 0;
        cHUDRider* rider = HUDWorld->Race.getRider(info->rider);
        cHUDMetrix* metrix = rider->getMetrix();
        if (rider->getViewIndex() >= numViews) {
            continue;
        }
        unsigned int flags = (mRenderFlags & ~info->renderFilterMask) | info->renderAddMask;
        if (flags & 0x100000) {
            if (info->renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_EventOutOfTime) {
                renderFinishMessage(defs, info, i, true);
            } else if (info->renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_EventComplete) {
                renderFinishMessage(defs, info, i, false);
            }
        }
        float wipeFrame = -1.0f;
        int recovered = 0;
        float wipeFill = 0.0f;
        cHUDFX* cashFx = metrix->getHUDfx(kHFX_CashOrPointsAdded);
        float cashScale = 1.0f;
        float cashT = -1.0f;
        if (!cashFx->isFree()) {
            cashT = cashFx->getAnimPercent();
            cashScale = popScale(cashT, 0.2f);
        }
        const char* bonusLabel = 0;
        if (hideAll) {
            continue;
        }
        for (int j = 0; j < metrix->getNumHUDfx(); j++) {
            cHUDFX* fx = metrix->getHUDfx(j);
            const char* str = fx->getDisplayStr();
            float t = fx->getAnimPercent();
            int data = fx->getData();
            int extra = fx->getAdditionalData();
            switch (fx->getID()) {
            case kHFX_PotentialPower:
                if (flags & 0x200000) {
                    tARGB colour;
                    if (info->uberGlowFrame >= 0.0f) {
                        colour = kUberPowerGlowColour;
                    } else {
                        defs[7].getColour(colour);
                    }
                    renderBar(t, cashScale, 1.0f, defs, 7, 4, uberBar, colour, i, 0);
                }
                break;
            case kHFX_CurrentPower:
                if (flags & 0x200000) {
                    tARGB colour;
                    if (info->uberGlowFrame >= 0.0f) {
                        colour = kUberPowerGlowColour;
                    } else if (t <= 0.35004237f) {
                        colour = kBoostBarLowColour;
                    } else if (t < 0.45003298f) {
                        tARGB from = kBoostBarLowColour;
                        tARGB to = kBoostBarMidColour;
                        blendColour(colour, from, to, ((t - cfm_sav::FE_HUD_Boost_kBoostBarLowThreshold) + 0.049995296f) * 10.000941f);
                    } else if (t <= 0.74995935f) {
                        colour = kBoostBarMidColour;
                    } else if (t < 0.84994996f) {
                        tARGB from = kBoostBarMidColour;
                        tARGB to = kBoostBarHighColour;
                        blendColour(colour, from, to, ((t - cfm_sav::FE_HUD_Boost_kBoostBarMidThreshold) + 0.049995296f) * 10.000941f);
                    } else {
                        colour = kBoostBarHighColour;
                    }
                    renderBar(t, cashScale, 1.0f, defs, 6, 2, uberBar, colour, i, 0);
                }
                break;
            case kHFX_TotalPoints:
                if (flags & 0x402) {
                    char buf[32];
                    int points = fx->DisplayInt + info->pointOffset;
                    snprintf(buf, sizeof(buf), "%d", points);
                    if (cashT < 0.0f) {
                        renderText(mpHUDFont, defs, kHUD_TotalPts, buf, i, 0, 0);
                    } else {
                        t2Vector scale(cashScale, cashScale);
                        tARGB colour = kLandTrickPointColourPeak;
                        renderText(mpHUDFont, defs, kHUD_TotalPts, buf, i, &scale, 0, &colour);
                    }
                    if (flags & 0x10) {
                        const char* places[3] = {"ST", "ND", "RD"};
                        t2Vector pos;
                        t2Vector scale;
                        tARGB colour;
                        defs[23].getPos(pos);
                        defs[23].getScale(scale);
                        float lineHeight = mpHUDFont->getMaxCharHeight() * scale.y;
                        defs[23].getColour(colour);
                        mpHUDFont->Color = colour;
                        mpHUDFont->setScale(scale);
                        float x = pos.x + scale.x * cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankScoreOffsetX;
                        float y = pos.y;
                        for (int k = 0; k < 3; k++) {
                            HUDWorld->Graphics.SetDrawLayer(defs[23].layer);
                            mpHUDFont->text(x + mSlopeStylePlaceInfo[k].scoreOffsetX, y,
                                            mSlopeStylePlaceInfo[k].scoreText);
                            y += lineHeight;
                        }
                        t2Vector half(scale.x * 0.5f, scale.y * 0.5f);
                        for (int k = 0; k < 3; k++) {
                            char name[16];
                            if (mSlopeStylePlaceInfo[k].aiIndex < 0) {
                                HUDWorld->Graphics.SetDrawLayer(defs[23].layer);
                                name[0] = k + '1';
                                name[1] = 0;
                                mpHUDFont->setScale(scale);
                                mpHUDFont->text(pos.x, pos.y, name);
                                float width = mpHUDFont->textExtent(mpHUDFont->Scale.x, mpHUDFont->Scale.y, name, 0,
                                                                    false);
                                mpHUDFont->setScale(half);
                                mpHUDFont->text(pos.x + 1.0f + width, pos.y + cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankOrdinalOffsetY, places[k]);
                            } else {
                                HUDWorld->Graphics.SetDrawLayer(defs[23].layer);
                                mpHUDFont->setScale(scale);
                                snprintf(name, sizeof(name), "%s", HUDWorld->Places[k].Short); // ONLINE: who they are
                                name[3] = 0;
                                mpHUDFont->text(pos.x, pos.y, name);
                                t2Vector boxPos(pos.x, pos.y);
                                t2Vector boxSize((x - pos.x) + mMaxScoreTextWidth, lineHeight);
                                tARGB boxColour = cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankBoxColour;
                                HUDWorld->Graphics.SetDrawLayer(defs[23].layer - 1);
                                renderQuad(boxPos, boxSize, one, boxColour);
                            }
                            pos.y += lineHeight;
                        }
                    }
                }
                break;
            case kHFX_BuildUber:
                if (flags & 0x200000) {
                    if (data != 0) {
                        mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                        float lo = 0.0f;
                        float hi = 0.11111111f;
                        for (signed char k = 0; k < data; k++) {
                            t2Vector bkgdScale = one;
                            if (t < lo) {
                                break;
                            }
                            int layer = 0;
                            if (t < hi && lo <= t) {
                                float grow = (hi - t) * 1.8001313f + 1.0f;
                                layer = 2;
                                bkgdScale.x *= grow;
                                bkgdScale.y *= grow;
                            }
                            t2Vector scale = bkgdScale;
                            letter = k + 1;
                            renderUberChar(defs, info, i, k, scale, bkgdScale, keUberCharState_UberLocked, layer);
                            lo = hi;
                            hi += 0.11111111f;
                        }
                        mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
                    }
                }
                break;
            case kHFX_TrickName:
                if (flags & 0x4000) {
                    renderMultiText(mpFEFont, defs, 29, str, i, 0);
                }
                break;
            case kHFX_StyleLabel:
                if (numViews == 1 && (flags & 0x4000000)) {
                    renderText(mpFEFont, defs, kHUD_TrickStyle, str, i, 0, 0);
                }
                break;
            case kHFX_CheckpointTime:
            case kHFX_SplitTime:
                if (flags & 4) {
                    if (mEventStateHFX == 0x50) {
                        float grow = 1.0f;
                        if (t < 0.5f) {
                            t += t;
                            grow = popScale(t, 0.1f);
                        }
                        int elem = kHUD_TimeBonusText;
                        tARGB colour = kRiderStatusValueMsgColour;
                        cTextureElement* texture = mpGenTexElem[7];
                        int time = fx->DisplayInt;
                        if (fx->ID == kHFX_SplitTime) {
                            texture = mpGenTexElem[6];
                            colour = kOppPointDiffAheadColour;
                            elem = kHUD_CheckpointText;
                            if (time < 0) {
                                colour = kOppPointDiffBehindColour;
                            }
                        }
                        const tHUDDef* def = &defs[elem];
                        t2Vector at;
                        t2Vector pos;
                        t2Vector size;
                        t2Vector scale;
                        tARGB elemColour;
                        def->getPos(pos);
                        def->getSize(size, texture);
                        def->getScale(scale);
                        scale.x *= grow;
                        scale.y *= grow;
                        size.x *= scale.x;
                        size.y *= scale.y;
                        calcElemPos(at, pos, size, one, def->pivotX, def->pivotY, i);
                        def->getColour(elemColour);
                        HUDWorld->Graphics.SetDrawLayer(def->layer);
                        renderBitmap(texture, at, size, one, elemColour);
                        int sign = 4;
                        if (time < 0) {
                            time = -time;
                            sign = 2;
                        }
                        int hours = time / 3600;
                        time %= 3600;
                        int mins = time / 60;
                        int secs = time % 60;
                        at.x += size.x * 0.5f;
                        at.y += size.y;
                        scale.x *= cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgScaleMult;
                        scale.y *= cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgScaleMult;
                        renderTime(hours, mins, secs, 0, sign, at, scale, colour, 0, -1, 0);
                    }
                }
                break;
            case kHFX_SplitPoints:
                if (flags & 2) {
                    if (mEventStateHFX != 0x50) {
                        break;
                    }
                    float grow = 1.0f;
                    if (t < 0.5f) {
                        t += t;
                        grow = popScale(t, 0.1f);
                    }
                    t2Vector at;
                    t2Vector pos;
                    t2Vector size;
                    t2Vector scale;
                    tARGB elemColour;
                    defs[kHUD_CheckpointText].getPos(pos);
                    defs[kHUD_CheckpointText].getSize(size, mpGenTexElem[6]);
                    defs[kHUD_CheckpointText].getScale(scale);
                    scale.x *= grow;
                    scale.y *= grow;
                    size.x *= scale.x;
                    size.y *= scale.y;
                    calcElemPos(at, pos, size, one, defs[kHUD_CheckpointText].pivotX, defs[kHUD_CheckpointText].pivotY, i);
                    defs[kHUD_CheckpointText].getColour(elemColour);
                    HUDWorld->Graphics.SetDrawLayer(defs[kHUD_CheckpointText].layer);
                    renderBitmap(mpGenTexElem[6], at, size, one, elemColour);
                    at.x += size.x * 0.5f;
                    at.y += size.y;
                    scale.x *= cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgScaleMult;
                    scale.y *= cfm_sav::FE_HUD_GeneralStatus_kRiderStatusValueMsgScaleMult;
                    int points = fx->DisplayInt;
                    char buf[32];
                    tARGB colour = kOppPointDiffAheadColour;
                    if (points >= 0) {
                        colour = kOppPointDiffBehindColour;
                        snprintf(buf, sizeof(buf), "+%d", points);
                    } else {
                        snprintf(buf, sizeof(buf), "%d", points);
                    }
                    mpHUDFont->setScale(scale);
                    mpHUDFont->Color = colour;
                    mpHUDFont->centertext(at.x, at.y, buf);
                    mpHUDFont->setScale(one);
                }
                break;
            case kHFX_Frag:
                if (flags & 0x100000) {
                    if (info->renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_Frag) {
                        t2Vector pos;
                        t2Vector size;
                        t2Vector scale;
                        t2Vector at;
                        tARGB colour;
                        defs[kHUD_Frag].getPos(pos);
                        defs[kHUD_Frag].getSize(size, mpGenTexElem[1]);
                        defs[kHUD_Frag].getScale(scale);
                        calcElemPos(at, pos, size, scale, defs[kHUD_Frag].pivotX, defs[kHUD_Frag].pivotY, i);
                        defs[kHUD_Frag].getColour(colour);
                        HUDWorld->Graphics.SetDrawLayer(defs[kHUD_Frag].layer);
                        renderBitmap(mpGenTexElem[1], at, size, scale, colour);
                    }
                }
                break;
            case kHFX_WrongWay:
                if (flags & 0x100000) {
                    if (info->renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_WrongWay) {
                        t2Vector pos;
                        t2Vector size;
                        t2Vector scale;
                        t2Vector at;
                        tARGB colour;
                        defs[kHUD_WrongWay].getPos(pos);
                        defs[kHUD_WrongWay].getSize(size, mpGenTexElem[25]);
                        defs[kHUD_WrongWay].getScale(scale);
                        calcElemPos(at, pos, size, scale, defs[kHUD_WrongWay].pivotX, defs[kHUD_WrongWay].pivotY, i);
                        defs[kHUD_WrongWay].getColour(colour);
                        HUDWorld->Graphics.SetDrawLayer(defs[kHUD_WrongWay].layer);
                        renderBitmap(mpGenTexElem[25], at, size, scale, colour);
                    }
                }
                break;
            case kHFX_EarnMonsterTrick:
                if (flags & 0x100000) {
                    if (info->renderCenterAreaDisplay == tHUDRiderInfo::keRenderCenterAreaDisplay_MonsterTrick) {
                        t2Vector pos;
                        t2Vector size;
                        t2Vector scale;
                        t2Vector at;
                        tARGB colour;
                        defs[kHUD_MonsterTrick].getPos(pos);
                        defs[kHUD_MonsterTrick].getSize(size, mpGenTexElem[24]);
                        defs[kHUD_MonsterTrick].getScale(scale);
                        calcElemPos(at, pos, size, scale, defs[kHUD_MonsterTrick].pivotX, defs[kHUD_MonsterTrick].pivotY, i);
                        defs[kHUD_MonsterTrick].getColour(colour);
                        HUDWorld->Graphics.SetDrawLayer(defs[kHUD_MonsterTrick].layer);
                        renderBitmap(mpGenTexElem[24], at, size, scale, colour);
                    }
                }
                break;
            case kHFX_EarnPoints:
            case kHFX_EarnRepeatPoints:
                if (flags & 0x4000000) {
                    if (!(flags & 0x200)) {
                        bool repeat = fx->ID == kHFX_EarnRepeatPoints;
                        mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                        int elem = kHUD_EarnPts;
                        float grow = 1.0f;
                        tRect rect;
                        tARGB colour;
                        t2Vector scale;
                        if (repeat) {
                            elem = kHUD_EarnRepPts;
                        }
                        if (t >= cfm_sav::FE_HUD_Trick_kEarnPointsCashSizeUpAnimFrameEnd) {
                            renderText(mpHUDFont, defs, elem, kHUD_TotalPts, t, str, i, 0, 0, 0, &rect, 127, 127);
                        } else {
                            float u = t * 4.827374f;
                            colour = kLandTrickPointColourPeak;
                            grow = popScale(u, 0.2f);
                            if (repeat) {
                                colour = kLandRepeatTrickPointColourPeak;
                            }
                            scale.x = grow;
                            scale.y = grow;
                            renderText(mpHUDFont, defs, elem, kHUD_TotalPts, t, str, i, &scale, 0, &colour, &rect, 127,
                                       127);
                        }
                        float alpha = 1.0f;
                        t2Vector scaleMul(grow, grow);
                        if (t > 1.0f) {
                            alpha = 0.0f;
                        } else if (t > 0.0f) {
                            alpha -= t;
                        }
                        t2Vector centre(rect.X + rect.W * 0.5f, rect.Y + rect.H * 0.5f);
                        renderTrickLevel(defs, data, i, &centre, &scaleMul, alpha);
                        mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
                    }
                }
                break;
            case kHFX_EarnComboPoints:
                if (flags & 0x4000000) {
                    if (!(flags & 0x200)) {
                        mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                        tARGB colour;
                        defs[kHUD_EarnCombo].getColour(colour);
                        float grow = 1.0f;
                        if (t < 0.3f) {
                            float u = t * 3.3333333f;
                            colour = kEarnBonusConfirmAnimColour;
                            grow = popScale(u, 0.2f);
                        }
                        t2Vector scale(grow, grow);
                        char buf[32];
                        snprintf(buf, sizeof(buf), "%s", str);
                        tRect rect;
                        renderText(mpHUDFont, defs, kHUD_EarnCombo, kHUD_TotalPts, t, buf, i, &scale, 0, &colour,
                                   &rect, 127, 127);
                        if (t < 0.6f) {
                            if (t > 0.3f) {
                                colour.A *= 1.0f - (t - 0.3f) * 3.3333333f;
                            }
                            t2Vector offset(0.0f, -rect.H);
                            snprintf(buf, sizeof(buf), "%dX Combo", data);
                            renderText(mpHUDFont, defs, kHUD_EarnCombo, buf, i, &scale, &offset, &colour, &rect);
                        }
                        mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
                    }
                }
                break;
            case kHFX_PotentialComboPoints:
                if (flags & 0x4000000) {
                    float grow = 1.0f;
                    tARGB colour = kComboIncreaseAnimColour;
                    const tARGB* colourPtr = 0;
                    float u = fx->getAnimPercent();
                    if (u < grow) {
                        colourPtr = &colour;
                        grow = popScale(u, 0.2f);
                    }
                    t2Vector scale(grow, grow);
                    t2Vector countScale(kComboCountScaleX * grow, kComboCountScaleY * grow);
                    tRect rect;
                    char buf[32];
                    t2Vector offset;
                    int alignX;
                    if (data >= 2) {
                        snprintf(buf, sizeof(buf), "%dX", data);
                        offset.x = kComboCountOffsetX;
                        offset.y = kComboCountOffsetY;
                        renderText(mpHUDFont, defs, 13, buf, i | 2, &countScale, &offset,
                                   colourPtr, &rect, 1, 0);
                        alignX = -1;
                        tARGB iconColour;
                        t2Vector pos;
                        t2Vector at;
                        t2Vector size(rect.H, rect.H);
                        defs[13].getPos(pos);
                        defs[13].getColour(iconColour);
                        offset.x += kComboIconGap - rect.W;
                        offset.y = 0.0f;
                        if (i) {
                            pos.x = 640.0f - pos.x;
                        }
                        pos.x += offset.x;
                        calcElemPos(at, pos, size, one, 1, 0, 0);
                        HUDWorld->Graphics.SetDrawLayer(defs[13].layer);
                        renderBitmap(mpGenTexElem[9], at, size, one, iconColour);
                        HUDWorld->Graphics.SetDrawLayer(defs[13].layer + 1);
                        switch (extra) {
                        case 3:
                            renderBitmap(mpGenTexElem[10], at, size, one, iconColour);
                            break;
                        case 2:
                            renderBitmap(mpGenTexElem[11], at, size, one, iconColour);
                            break;
                        case 1:
                            renderBitmap(mpGenTexElem[12], at, size, one, iconColour);
                            break;
                        case 0:
                            renderBitmap(mpGenTexElem[13], at, size, one, iconColour);
                            break;
                        }
                    } else {
                        alignX = 0;
                    }
                    snprintf(buf, sizeof(buf), "+%s", str);
                    renderText(mpHUDFont, defs, 13, buf, static_cast<signed char>(i | 2),
                               &scale, 0, colourPtr, &rect, alignX, -1);
                    offset.y = -rect.H;
                    offset.x = 0.0f;
                    renderText(mpHUDFont, defs, 13, "Combo", static_cast<signed char>(i | 2),
                               &scale, &offset, colourPtr, &rect, alignX, -1);
                    if (data == 1) {
                        tARGB iconColour;
                        t2Vector pos;
                        t2Vector at;
                        t2Vector size(rect.H * 2.4f, rect.H * 2.4f);
                        defs[13].getPos(pos);
                        defs[13].getColour(iconColour);
                        offset.x += kComboSingleIconGap - rect.W * 0.5f;
                        offset.y = 0.0f;
                        if (i) {
                            pos.x = 640.0f - pos.x;
                        }
                        pos.x += offset.x;
                        calcElemPos(at, pos, size, one, 1, 0, 0);
                        HUDWorld->Graphics.SetDrawLayer(defs[13].layer);
                        renderBitmap(mpGenTexElem[9], at, size, one, iconColour);
                        HUDWorld->Graphics.SetDrawLayer(defs[13].layer + 1);
                        switch (extra) {
                        case 3:
                            renderBitmap(mpGenTexElem[10], at, size, one, iconColour);
                            break;
                        case 2:
                            renderBitmap(mpGenTexElem[11], at, size, one, iconColour);
                            break;
                        case 1:
                            renderBitmap(mpGenTexElem[12], at, size, one, iconColour);
                            break;
                        case 0:
                            renderBitmap(mpGenTexElem[13], at, size, one, iconColour);
                            break;
                        }
                    }
                }
                break;
            case kHFX_PotentialBonusPoints:
                if (flags & 0x4000000) {
                    float grow = 1.0f;
                    tARGB colour = kBonusIncreaseAnimColour;
                    const tARGB* colourPtr = 0;
                    float u = fx->getAnimPercent();
                    if (u < grow) {
                        colourPtr = &colour;
                        grow = popScale(u, 0.2f);
                    }
                    t2Vector scale(grow, grow);
                    char buf[32];
                    snprintf(buf, sizeof(buf), "+%s", str);
                    renderText(mpHUDFont, defs, kHUD_BonusPotential, buf, i, &scale, 0, colourPtr);
                    cTextureElement* texture = mpGenTexElem[23];
                    t2Vector at;
                    t2Vector pos;
                    t2Vector size;
                    t2Vector elemScale;
                    tARGB elemColour;
                    defs[kHUD_BonusPotentialDesc].getPos(pos);
                    defs[kHUD_BonusPotentialDesc].getSize(size, texture);
                    defs[kHUD_BonusPotentialDesc].getScale(elemScale);
                    elemScale.x *= grow;
                    elemScale.y *= grow;
                    size.x *= elemScale.x;
                    size.y *= elemScale.y;
                    calcElemPos(at, pos, size, one, defs[kHUD_BonusPotentialDesc].pivotX, defs[kHUD_BonusPotentialDesc].pivotY, i);
                    if (colourPtr != 0) {
                        elemColour = *colourPtr;
                    } else {
                        defs[kHUD_BonusPotentialDesc].getColour(elemColour);
                    }
                    HUDWorld->Graphics.SetDrawLayer(defs[15].layer);
                    renderBitmap(texture, at, size, one, elemColour);
                }
                break;
            case kHFX_LosePoints:
            case kHFX_LoseComboBonusPoints:
            case kHFX_LoseBonusPoints:
                if (flags & 0x4000000) {
                    int elem = kHUD_LosePts0;
                    if (fx->ID == kHFX_LoseComboBonusPoints) {
                        elem = 13;
                    } else if (fx->ID == kHFX_LoseBonusPoints) {
                        elem = kHUD_BonusPotential;
                    }
                    mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                    const tHUDDef* from = &defs[elem];
                    float t2 = t * t;
                    t2Vector fromPos;
                    t2Vector toPos;
                    from->getPos(fromPos);
                    defs[kHUD_LosePts1].getPos(toPos);
                    float width = mpHUDFont->textExtent(mpHUDFont->Scale.x, mpHUDFont->Scale.y, str, 0, false);
                    t2Vector fromAt;
                    t2Vector toAt;
                    calcElemPos(fromAt, fromPos, t2Vector(width, 0.0f), one, from->pivotX, from->pivotY, i);
                    calcElemPos(toAt, toPos, t2Vector(width, 0.0f), one, defs[kHUD_LosePts1].pivotX, defs[kHUD_LosePts1].pivotY, i);
                    t2Vector at = (toAt - fromAt) * t2 + fromAt;
                    t4Vector fromColour;
                    t4Vector toColour;
                    from->getColour(fromColour);
                    defs[kHUD_LosePts1].getColour(toColour);
                    t4Vector colour = (toColour - fromColour) * t + fromColour;
                    mpHUDFont->Color = tARGB(colour.w, colour.x, colour.y, colour.z);
                    t2Vector fromScale;
                    t2Vector toScale;
                    from->getScale(fromScale);
                    defs[kHUD_LosePts1].getScale(toScale);
                    t2Vector scale = (toScale - fromScale) * t + fromScale;
                    mpHUDFont->setScale(scale);
                    HUDWorld->Graphics.SetDrawLayer(from->layer);
                    renderExplodeText(str, t, mpHUDFont, at.x, at.y);
                    mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
                }
                break;
            case kHFX_PotentialPoints:
                if (flags & 0x4000000) {
                    t2Vector scale(1.0f, 1.0f);
                    float frame = info->potentialTrickLevelChangeAnimFrame;
                    if (frame >= 0.0f) {
                        float grow = popScale(frame, 0.2f);
                        scale.x = grow;
                        scale.y = grow;
                    }
                    renderText(mpHUDFont, defs, kHUD_PotentialPts, str, i, 0, 0);
                    renderTrickLevel(defs, data, i, 0, &scale, 1.0f);
                }
                break;
            case kHFX_TrickMultiplier:
                if (flags & 0x4000000) {
                    char buf[16];
                    snprintf(buf, sizeof(buf), "X%s", str);
                    if (t < 1.0f) {
                        tARGB colour = kTrickMultAnimColour;
                        float grow = popScale(t, 0.15f);
                        t2Vector scale(grow, grow);
                        renderText(mpHUDFont, defs, kHUD_TrickMultiplier, buf, i, &scale, 0, &colour);
                    } else {
                        renderText(mpHUDFont, defs, kHUD_TrickMultiplier, buf, i, 0, 0);
                    }
                }
                break;
            case kHFX_EarnAirTimePoints:
                bonusLabel = "BIG AIR";
                break;
            case kHFX_EarnLongRailPoints:
                bonusLabel = "LONG RAIL";
                break;
            case kHFX_EarnLongPressPoints:
                bonusLabel = "LONG PRESS";
                break;
            case kHFX_EarnLongHandplantPoints:
                bonusLabel = "LONG PLANT";
                break;
            case kHFX_EarnLongGrabPoints:
                bonusLabel = "LONG GRAB";
                break;
            case kHFX_AirUber:
                if (flags & 0x200000) {
                    if (info->uberSpinFrame < 0.0f) {
                        break;
                    }
                    mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                    signed char k = letter;
                    t2Vector bkgdScale = one;
                    int end = letter + data;
                    bkgdScale.x *= (info->uberSpinFrame - 0.5f) + (info->uberSpinFrame - 0.5f);
                    for (; k < end; k++) {
                        t2Vector scale = one;
                        renderUberChar(defs, info, i, k, scale, bkgdScale, keUberCharState_UberInProgress, 0);
                    }
                    mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
                    letter = end;
                }
                break;
            case kHFX_EarnWipeoutRecover:
                renderText(mpFEFont, defs, kHUD_WipeOutRecoverMsg, "RECOVERED!", i, 0, 0);
                recovered = 1;
                wipeFrame = t;
                wipeFill = 1.0f;
                break;
            case kHFX_WipeoutRecover:
                if (wipeFrame < 0.0f) {
                    wipeFrame = 0.0f;
                    wipeFill = t;
                }
                break;
            }
        }

        if (bonusLabel && numViews == 1 && (flags & 0x4000000)) {
            renderText(mpFEFont, defs, kHUD_Bonus, bonusLabel, i, 0, 0);
        }
        if (wipeFrame >= 0.0f) {
            float grow = 1.0f;
            if (wipeFrame < cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterScaleMultEndFrame) {
                float u = wipeFrame * 3.3330898f;
                grow = cSinCosTable::gSinCosTable[static_cast<int>(u * 12.566371f * (256.0f / EA::Math::kPi)) & 0x1FF] *
                           cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterScaleMultChangeMax * (1.0f - u * u) +
                       1.0f;
            }
            float alpha = 1.0f;
            if (wipeFrame > cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterFadeOutEndFrame) {
                alpha = 0.0f;
            } else if (wipeFrame > cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterFadeOutStartFrame) {
                alpha = 1.0f - (wipeFrame - cfm_sav::FE_HUD_WipeoutMeter_kWipeoutRecoverSuccessMeterFadeOutStartFrame) * 4.9981575f;
            }
            t2Vector scale(grow, grow);
            renderWipeoutMeter(defs, wipeoutBar, wipeFill, i, !recovered && (flags & 0x1000000), scale, alpha);
        }
        if (flags & 0x200000) {
            int glowLayer = defs[5].layer - 1;
            bool glowing = info->uberGlowFrame >= 0.0f;
            {
                t2Vector at;
                t2Vector pos;
                t2Vector size;
                tARGB colour;
                defs[3].getPos(pos);
                defs[3].getSize(size, mpSphereElem);
                if (glowing) {
                    colour = info->uberGlowColour;
                    float frame = info->uberGlowFrame;
                    if (frame < 1.0f) {
                        size.x *= frame;
                    } else {
                        size.x *= 2.0f - frame;
                    }
                } else {
                    defs[3].getColour(colour);
                }
                calcElemPos(at, pos, size, one, defs[3].pivotX, defs[3].pivotY, i);
                HUDWorld->Graphics.SetDrawLayer(defs[3].layer);
                renderBitmap(mpSphereElem, at, size, one, colour);
                at.x -= cfm_sav::FE_HUD_Boost_kUberBoostGlobeGlowSizeOffset;
                at.y -= cfm_sav::FE_HUD_Boost_kUberBoostGlobeGlowSizeOffset;
                size.x += 34.001957f;
                size.y += 34.001957f;
                if (info->uberGlowFrame >= 0.0f) {
                    HUDWorld->Graphics.SetDrawLayer(glowLayer);
                    renderGlow(info->uberGlowColour, at, size, info->uberGlowFrame, 1.0f, 1.0f, cfm_sav::FE_HUD_Boost_kUberGlowAlphaMin, cfm_sav::FE_HUD_Boost_kUberGlowAlphaMax);
                }
            }
            tARGB colour;
            tRect rect;
            if (glowing) {
                colour = info->uberGlowColour;
            } else {
                defs[4].getColour(colour);
            }
            renderBar(1.0f, cashScale, 1.0f, defs, 4, 0, uberBar, colour, i, &rect);
            if (info->uberGlowFrame >= 0.0f) {
                t2Vector rectPos(rect.X, rect.Y);
                t2Vector rectSize(rect.W, rect.H);
                HUDWorld->Graphics.SetDrawLayer(glowLayer);
                renderGlow(info->uberGlowColour, rectPos, rectSize, info->uberGlowFrame, cfm_sav::FE_HUD_Boost_kBoostBarUberCoilScaleX, cfm_sav::FE_HUD_Boost_kBoostBarUberCoilScaleY, cfm_sav::FE_HUD_Boost_kUberGlowAlphaMin,
                           cfm_sav::FE_HUD_Boost_kUberGlowAlphaMax);
            }
            int set;
            if (glowing) {
                colour = info->uberGlowColour;
                set = 3;
            } else {
                defs[5].getColour(colour);
                set = 1;
            }
            renderBar(1.0f, cashScale, 1.0f, defs, 5, set, uberBar, colour, i, &rect);
            if (info->uberGlowFrame >= 0.0f) {
                t2Vector rectPos(rect.X, rect.Y);
                t2Vector rectSize(rect.W, rect.H);
                HUDWorld->Graphics.SetDrawLayer(glowLayer);
                renderGlow(info->uberGlowColour, rectPos, rectSize, info->uberGlowFrame, cfm_sav::FE_HUD_Boost_kBoostBarUberStemScaleX, cfm_sav::FE_HUD_Boost_kBoostBarUberStemScaleY, cfm_sav::FE_HUD_Boost_kUberGlowAlphaMin,
                           cfm_sav::FE_HUD_Boost_kUberGlowAlphaMax);
            }
            if (letter < 9) {
                mpHUDFont->setShadowOffset(t2Vector(0.0f, 0.0f));
                for (signed char k = letter; k < 9; k++) {
                    t2Vector scale = one;
                    renderUberChar(defs, info, i, k, scale, one, keUberCharState_Unlit, 0);
                }
                mpHUDFont->setShadowOffset(t2Vector(2.0f, 2.0f));
            }
        }
        if ((flags & 1) && info->currRank >= 0) {
            renderRank(defs, info, i);
        }
        if (flags & 0x8000) {
            renderSpeed(defs, rider, i);
        }
        if (flags & 0x10000000) {
            t2Vector pos;
            t2Vector size;
            t2Vector scale;
            t2Vector at;
            tARGB colour;
            defs[kHUD_Switch].getPos(pos);
            defs[kHUD_Switch].getSize(size, mpSwitchElem);
            defs[kHUD_Switch].getScale(scale);
            calcElemPos(at, pos, size, scale, defs[kHUD_Switch].pivotX, defs[kHUD_Switch].pivotY, i);
            defs[kHUD_Switch].getColour(colour);
            if (rider->IsRidingFakie == rider->IsGoofyStance) {
                colour.A *= 0.2f;
            }
            HUDWorld->Graphics.SetDrawLayer(defs[kHUD_Switch].layer);
            renderBitmap(mpSwitchElem, at, size, scale, colour);
        }
        {
            if (numViews < 2) {
                // PORT: anchored like the rest of the HUD.
                float offset = portHUDOffset(HUDWorld->Layout->HUD1P[52].px);
                HUDWorld->Graphics.SetViewportOrthographic(-offset, 0.0f, 640.0f - offset, 480.0f, 0.0f, 1.0f,
                                                                      true, false);
                info->riderPart.renderProgress(rider);
                HUDWorld->Graphics.SetViewportOrthographic(0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, true, false);
            }
        }
    }

    switch (mEventStateHFX) {
    case 8: {
        cTextureElement* texture = mpCountdownElements[0];
        t2Vector pos;
        t2Vector size;
        t2Vector scale;
        t2Vector at;
        tARGB colour;
        defs[kHUD_CountGo].getPos(pos);
        defs[kHUD_CountGo].getSize(size, texture);
        defs[kHUD_CountGo].getScale(scale);
        float grow = mEventStateFrame * 0.6f + 0.4f;
        size.x *= grow;
        size.y *= grow;
        calcElemPos(at, pos, size, scale, defs[kHUD_CountGo].pivotX, defs[kHUD_CountGo].pivotY, 0);
        defs[kHUD_CountGo].getColour(colour);
        colour.A = 1.0f - (mEventStateFrame - 0.6f) * 1.6666666f;
        HUDWorld->Graphics.SetDrawLayer(defs[kHUD_CountGo].layer);
        renderBitmap(texture, at, size, scale, colour);
        break;
    }
    case 0x50: {
        int ticks = HUDWorld->Race.getCountdownTicksLeft();
        if (ticks > 0) {
            int part = ticks % 60;
            float alpha = 1.0f;
            int number = (part != 0) + ticks / 60;
            float frame = part * 0.016666668f;
            cTextureElement* texture = mpCountdownElements[number];
            if (frame < 0.1f) {
                alpha = frame * 10.0f;
            } else if (frame > 0.6f) {
                alpha = 1.0f - (frame - 0.6f) * 1.6666666f;
            }
            const tHUDDef* def = &defs[number + kHUD_CountGo];
            t2Vector pos;
            t2Vector size;
            t2Vector scale;
            t2Vector at;
            tARGB colour;
            def->getPos(pos);
            def->getSize(size, texture);
            def->getScale(scale);
            float grow = frame * 0.6f + 0.4f;
            size.x *= grow;
            size.y *= grow;
            calcElemPos(at, pos, size, scale, def->pivotX, def->pivotY, 0);
            def->getColour(colour);
            colour.A = alpha;
            HUDWorld->Graphics.SetDrawLayer(def->layer);
            renderBitmap(texture, at, size, scale, colour);
        }
        break;
    }
    }
    int endTimer = HUDWorld->Race.EndOfRaceTimer; // ONLINE: SSX Online's minute, in place of the AI's
    if (endTimer > 0) {
        int secs = static_cast<int>(endTimer * 0.016666668f);
        int mins = secs / 60;
        int rem = secs % 60;
        cUILocaleInterface* locale = HUDWorld->UI.getLocaleInterface();
        unsigned short* title = locale ? locale->getStringByHash(GetHashValue32(HUDWorld->Race.Rider.Finished ? "kT_OVRCMNWaitPlayer" : "kT_OVRCMNTimeLeft")) : 0;
        if (title) {
            renderText(mpFEFont, defs, kHUD_EndOfRaceTitle, title, 0, 0, 0);
        }
        renderTime(0, mins, rem, 0, 0, defs, kHUD_EndOfRaceTimer, 0, 0, 0, 0);
    }
    mClockShown = false; // ONLINE
    if (!hideAll) {
        mClockShown = (mRenderFlags & 4) != 0; // ONLINE
        if (mRenderFlags & 4) {
            tARGB alert = kTimeExpiryWarningColour;
            renderTime(mTimeHour, mTimeMin, mTimeSec, mTimeSecFrac,
                          port_time_milliseconds() ? 8 : (static_cast<int>(mRenderFlags) >> 3) & 1, // PORT
                          defs, kHUD_Time, 0, 0, 0, mTimeAlertAnimFrame >= 0.5f ? &alert : 0);
        }
    }
    HUDWorld->Graphics.PopDrawState();
    HUDWorld->Graphics.PopView();
}

// Places an element: works out its left edge and top edge from its position, size, scale and alignment.
void cOVStateHUD1P::calcElemPos(t2Vector& out, const t2Vector& pos, const t2Vector& size, const t2Vector& scale,
                                int alignX, int alignY, int flags)
{
    out.x = calcElemPosX(pos.x, size.x, scale.x, alignX, flags);
    out.y = calcElemPosY(pos.y, size.y, scale.y, alignY);
}

// Draws the texture's rectangle of the bank texture as a quad of size times scale at pos, in colour.
void cOVStateHUD1P::renderBitmap(cTextureElement* texture, const t2Vector& pos, const t2Vector& size,
                                 const t2Vector& scale, const tARGB& colour)
{
    if (texture == 0) {
        return;
    }
    HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
    tBxVertex verts[4];
    for (int i = 0; i < 4; i++) {
        verts[i].a = static_cast<int>(colour.A * 128.0f);
        verts[i].r = static_cast<int>(colour.R * 128.0f);
        verts[i].g = static_cast<int>(colour.G * 128.0f);
        verts[i].b = static_cast<int>(colour.B * 128.0f);
        verts[i].one = 1.0f;
    }
    float x1 = pos.x + size.x * scale.x;
    float y1 = pos.y + size.y * scale.y;
    verts[0].u = texture->mLeft;
    verts[0].v = texture->mTop;
    verts[1].u = texture->mRight;
    verts[1].v = texture->mTop;
    verts[2].u = texture->mLeft;
    verts[2].v = texture->mBottom;
    verts[3].u = texture->mRight;
    verts[3].v = texture->mBottom;
    verts[0].p = t4Vector(pos.x, pos.y, 0.0f, 1.0f);
    verts[1].p = t4Vector(x1, pos.y, 0.0f, 1.0f);
    verts[2].p = t4Vector(pos.x, y1, 0.0f, 1.0f);
    verts[3].p = t4Vector(x1, y1, 0.0f, 1.0f);
    HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
}

// Untextured: clears texture stage 0, then draws the four corners of size times scale from pos.
void cOVStateHUD1P::renderQuad(const t2Vector& pos, const t2Vector& size, const t2Vector& scale, const tARGB& colour)
{
    tBxVertex verts[4];
    for (int i = 0; i < 4; i++) {
        verts[i].a = static_cast<int>(colour.A * 128.0f);
        verts[i].r = static_cast<int>(colour.R * 255.0f);
        verts[i].g = static_cast<int>(colour.G * 255.0f);
        verts[i].b = static_cast<int>(colour.B * 255.0f);
        verts[i].one = 1.0f;
    }
    float x1 = pos.x + size.x * scale.x;
    float y1 = pos.y + size.y * scale.y;
    verts[0].p = t4Vector(pos.x, pos.y, 0.0f, 1.0f);
    verts[1].p = t4Vector(x1, pos.y, 0.0f, 1.0f);
    verts[2].p = t4Vector(pos.x, y1, 0.0f, 1.0f);
    verts[3].p = t4Vector(x1, y1, 0.0f, 1.0f);
    HUDWorld->Graphics.SetTexture(-1, 0);
    HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
}

// Draws text one character at a time, each pushed away from the middle of the string by t times an offset made
// from its position and character code, so the text flies apart as t grows.
void cOVStateHUD1P::renderExplodeText(const char* text, float t, cFont* font, float x, float y)
{
    t2Vector scale = font->getScale();
    int len = static_cast<int>(strlen(text));
    char ch[2];
    ch[1] = 0;
    for (int i = 0; i < len; i++) {
        ch[0] = text[i];
        bool left = false;
        int dist = i - (len >> 1);
        if (dist == 0) {
            dist++;
        } else if (dist < 0) {
            left = true;
            dist = -dist;
        }
        float dx = (dist * (ch[0] & 0xF) * 4) & 0x7F;
        float dy = -(float)(((dist + dist) * ((ch[0] & 0x7F) >> 1) * 5) & 0x7F);
        if (left) {
            dx = -dx;
        }
        font->text(x + t * dx, y + t * dy, ch);
        const tGlyph* glyph = font->findChar(ch[0]);
        if (glyph != 0) { // ONLINE: not every letter there is is in the font
            x += (glyph->xoffset + glyph->width) * scale.x;
        }
    }
}

// renderTime placed, scaled and coloured by element idx of defs: its position plus posOff and its scale times
// scaleMul when given, its colour unless color overrides it, its pivots and the reflect flags (devvy: renderTime1).
void cOVStateHUD1P::renderTime(int hour, int min, int sec, int frac, int flags, const tHUDDef* defs, int idx,
                                  int reflect, const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color)
{
    t2Vector pos;
    t2Vector scale;
    tARGB col;
    const tHUDDef* def = &defs[idx];
    def->getPos(pos);
    def->getScale(scale);
    if (scaleMul != 0) {
        scale.x *= scaleMul->x;
        scale.y *= scaleMul->y;
    }
    if (posOff != 0) {
        pos.x += posOff->x;
        pos.y += posOff->y;
    }
    if (color == 0) {
        def->getColour(col);
    } else {
        col = *color;
    }
    renderTime(hour, min, sec, frac, flags, pos, scale, col, defs[idx].pivotX, defs[idx].pivotY, reflect);
}

void cOVStateHUD1P::renderTime(int hour, int min, int sec, int frac, int flags, const t2Vector& pos,
                               const t2Vector& scale, const tARGB& colour, int alignX, int alignY, int alignFlags)
{
    float pairs = 3.0f;
    if (flags & 1) {
        pairs = 4.0f;
    }
    // PORT: flag 8 is minutes, seconds and milliseconds (frac in thousandths), with hours only once there are any.
    const bool milliseconds = (flags & 8) != 0;
    const int firstPair = milliseconds && hour == 0 ? 1 : 0;
    if (milliseconds) {
        pairs = 4.5f - firstPair;
    }
    t2Vector size;
    t2Vector at;
    size.y = mpHUDFont->MaxCharHeight * mpHUDFont->BaseScale.y;
    size.x = mTimeValueWidth * pairs + (mTimeSeparatorWidth + 2.0f + 2.0f) * (pairs - 1.0f);
    calcElemPos(at, pos, size, scale, alignX, alignY, alignFlags);
    mpHUDFont->setScale(scale);
    mpHUDFont->setColor(colour);

    float valueStep = (mTimeValueWidth + 2.0f) * scale.x;
    float separatorStep = (mTimeSeparatorWidth + 2.0f) * scale.x;
    float digitOne = mDigitOneOffsetX * scale.x;
    if (flags & 6) {
        if (flags & 2) {
            mpHUDFont->text(at.x, at.y, "-");
        } else {
            mpHUDFont->text(at.x, at.y, "+");
        }
        at.x += mTimePrefixWidth;
    }

    char digits[3][4];
    snprintf(digits[0], sizeof(digits[0]), "%02d", hour);
    snprintf(digits[1], sizeof(digits[1]), "%02d", min);
    snprintf(digits[2], sizeof(digits[2]), "%02d", sec);
    // A '1' is narrower: move the pair right by the offset for each one.
    float firstOffset = 0;
    if (digits[firstPair][0] == '1') {
        firstOffset = digitOne;
    }
    if (digits[firstPair][1] == '1') {
        firstOffset += digitOne;
    }
    mpHUDFont->text(at.x + firstOffset, at.y, digits[firstPair]);
    at.x += valueStep;
    for (int i = firstPair + 1; i < 3; i++) {
        char* pair = digits[i];
        mpHUDFont->text(at.x, at.y, mpTimeDivider);
        at.x += separatorStep;
        float offset = 0;
        if (pair[0] == '1') {
            offset = digitOne;
        }
        if (pair[1] == '1') {
            offset += digitOne;
        }
        mpHUDFont->text(at.x + offset, at.y, pair);
        at.x += valueStep;
    }
    if (flags & 1) {
        mpHUDFont->textf(at.x, at.y, ".%02d", frac);
        at.x += mpHUDFont->textExtent(scale.x, scale.y, ".00", 0, false); // ONLINE
    }
    if (milliseconds) {
        // Each digit in a column of its own, so that they don't jump about as they change.
        mpHUDFont->text(at.x, at.y, ".");
        at.x += separatorStep;
        char text[8];
        snprintf(text, sizeof(text), "%03d", frac);
        for (int i = 0; i < 3; i++) {
            char digit[2] = { text[i], 0 };
            mpHUDFont->text(at.x + (text[i] == '1' ? digitOne : 0.0f), at.y, digit);
            at.x += valueStep * 0.5f;
        }
    }
    mTimeEnd = at; // ONLINE
}

void cOVStateHUD1P::renderText(cFont* font, const tHUDDef* defs, int idx, const char* str, int reflect,
                               const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color, tRect* rect,
                               int alignX, int alignY)
{
    t2Vector one(1.0f, 1.0f);
    t2Vector pos;
    t2Vector scale;
    tRect extent;
    t2Vector at;
    const tHUDDef* def = &defs[idx];
    def->getPos(pos);
    def->getScale(scale);
    if (scaleMul != 0) {
        scale.x *= scaleMul->x;
        scale.y *= scaleMul->y;
    }
    font->setScale(scale);
    font->textExtent(str, &extent, false);
    int ax = (alignX == 127) ? def->pivotX : alignX;
    int ay = (alignY == 127) ? defs[idx].pivotY : alignY;
    calcElemPos(at, pos, t2Vector(extent.W, extent.H), one, ax, ay, reflect);
    if (posOff != 0) {
        at.x += posOff->x;
        at.y += posOff->y;
    }
    if (rect != 0) {
        rect->X = at.x;
        rect->Y = at.y;
        rect->W = extent.W;
        rect->H = extent.H;
    }
    tARGB colour;
    if (color == 0) {
        defs[idx].getColour(colour);
    } else {
        colour = *color;
    }
    tARGB shadow(colour.A, 0.0f, 0.0f, 0.0f);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[idx].layer);
    font->setColor(colour);
    font->ShadowColor = shadow;
    font->text(at.x, at.y, str);
    font->ShadowColor = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    font->setScale(one);
}

// Draws text between two HUD elements (PSP name and signature): blend 0 is element idx1 and 1 element idx2, with
// the position, the scale and (without a colour) the colour interpolated; the end colour fades out. 127 for alignX
// or alignY takes the element pivots. The layer is element 26s.
void cOVStateHUD1P::renderText(cFont* font, const tHUDDef* defs, int idx1, int idx2, float blend, const char* str,
                               int reflect, const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color,
                               tRect* rect, int alignX, int alignY)
{
    t2Vector scale;
    tRect extent;
    t2Vector pos1;
    t2Vector esc1;
    t2Vector pos2;
    t2Vector esc2;
    t2Vector out1;
    t2Vector out2;
    t2Vector size1;
    t2Vector size2;
    t2Vector resEsc;
    t2Vector resPos;
    t2Vector dEsc;
    scale.x = 1.0f;
    scale.y = 1.0f;
    font->Scale.x = font->BaseScale.x;
    font->Scale.y = font->BaseScale.y;
    font->textExtent(font->Scale.x, font->Scale.y, str, &extent, false);
    const tHUDDef* startDef = &defs[idx1];
    startDef->getPos(pos1);
    startDef->getScale(esc1);
    if (scaleMul != 0) {
        esc1.x *= scaleMul->x;
        esc1.y *= scaleMul->y;
    }
    const tHUDDef* endDef = &defs[idx2];
    endDef->getPos(pos2);
    endDef->getScale(esc2);
    if (scaleMul != 0) {
        esc2.x *= scaleMul->x;
        esc2.y *= scaleMul->y;
    }
    size1.x = extent.W * esc1.x;
    size1.y = extent.H * esc1.y;
    size2.x = extent.W * esc2.x;
    size2.y = extent.H * esc2.y;
    int ax1 = (alignX == 127) ? startDef->pivotX : (signed char)alignX;
    int ay1 = (alignY == 127) ? defs[idx1].pivotY : (signed char)alignY;
    int ax2 = (alignX == 127) ? defs[idx2].pivotX : (signed char)alignX;
    int ay2 = (alignY == 127) ? defs[idx2].pivotY : (signed char)alignY;
    calcElemPos(out1, pos1, size1, scale, ax1, ay1, reflect);
    calcElemPos(out2, pos2, size2, scale, ax2, ay2, reflect);
    dEsc.x = esc2.x - esc1.x;
    dEsc.y = esc2.y - esc1.y;
    {
        t2Vector dOutT;
        t2Vector dOut;
        dOut.x = out2.x - out1.x;
        dOut.y = out2.y - out1.y;
        dOutT.x = dOut.x * blend;
        dOutT.y = dOut.y * blend;
        resPos.x = dOutT.x + out1.x;
        resPos.y = dOutT.y + out1.y;
        resEsc.x = dEsc.x * blend + esc1.x;
        resEsc.y = dEsc.y * blend + esc1.y;
    }
    if (posOff != 0) {
        resPos.x = resPos.x + posOff->x;
        resPos.y = resPos.y + posOff->y;
    }
    if (rect != 0) {
        rect->X = resPos.x;
        rect->Y = resPos.y;
        rect->W = extent.W * resEsc.x;
        rect->H = extent.H * resEsc.y;
    }
    tARGB col;
    if (color == 0) {
        t4Vector startColour;
        t4Vector endColour;
        defs[idx1].getColour(startColour);
        defs[idx2].getColour(endColour);
        endColour.w = 0.0f;
        t4Vector blended = (endColour - startColour) * blend + startColour;
        col = tARGB(blended.w, blended.x, blended.y, blended.z);
    } else {
        col = *color;
        col.A = col.A * (1.0f - blend);
    }
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[26].layer);
    font->Color = col;
    float baseScaleX = font->BaseScale.x;
    float blendScaleX = resEsc.x;
    float blendScaleY = resEsc.y;
    float baseScaleY = font->BaseScale.y;
    font->Scale.y = baseScaleY * blendScaleY;
    font->Scale.x = baseScaleX * blendScaleX;
    font->text(resPos.x, resPos.y, str);
    font->Scale.x = font->BaseScale.x * scale.x;
    font->Scale.y = font->BaseScale.y * scale.y;
}

void cOVStateHUD1P::renderText(cFont* font, const tHUDDef* defs, int idx, const unsigned short* str, int reflect,
                               const t2Vector* scaleMul, const t2Vector* posOff, const tARGB* color, tRect* rect,
                               int alignX, int alignY)
{
    t2Vector one(1.0f, 1.0f);
    t2Vector pos;
    t2Vector scale;
    tRect extent;
    t2Vector at;
    const tHUDDef* def = &defs[idx];
    def->getPos(pos);
    def->getScale(scale);
    if (scaleMul != 0) {
        scale.x *= scaleMul->x;
        scale.y *= scaleMul->y;
    }
    font->setScale(scale);
    font->textExtent(str, &extent, false);
    int ax = (alignX == 127) ? def->pivotX : alignX;
    int ay = (alignY == 127) ? defs[idx].pivotY : alignY;
    calcElemPos(at, pos, t2Vector(extent.W, extent.H), one, ax, ay, reflect);
    if (posOff != 0) {
        at.x += posOff->x;
        at.y += posOff->y;
    }
    if (rect != 0) {
        rect->X = at.x;
        rect->Y = at.y;
        rect->W = extent.W;
        rect->H = extent.H;
    }
    tARGB colour;
    if (color == 0) {
        defs[idx].getColour(colour);
    } else {
        colour = *color;
    }
    tARGB shadow(colour.A, 0.0f, 0.0f, 0.0f);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[idx].layer);
    font->setColor(colour);
    font->ShadowColor = shadow;
    font->text(at.x, at.y, str);
    font->ShadowColor = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    font->setScale(one);
}

// The 16-bit string form of renderText above (the PSP has the wide overload of the one-element
// renderText only): the same blend between elements idx1 and idx2, measured and drawn with the wide cFont calls.
// Nothing in retail calls it.
void cOVStateHUD1P::renderText(cFont* font, const tHUDDef* defs, int idx1, int idx2, float blend,
                               const unsigned short* str, int reflect, const t2Vector* scaleMul,
                               const t2Vector* posOff, const tARGB* color, tRect* rect, int alignX, int alignY)
{
    t2Vector scale;
    tRect extent;
    t2Vector pos1;
    t2Vector esc1;
    t2Vector pos2;
    t2Vector esc2;
    t2Vector out1;
    t2Vector out2;
    t2Vector size1;
    t2Vector size2;
    t2Vector resEsc;
    t2Vector resPos;
    t2Vector dEsc;
    scale.x = 1.0f;
    scale.y = 1.0f;
    font->Scale.x = font->BaseScale.x;
    font->Scale.y = font->BaseScale.y;
    font->textExtent(font->Scale.x, font->Scale.y, str, &extent, false);
    const tHUDDef* startDef = &defs[idx1];
    startDef->getPos(pos1);
    startDef->getScale(esc1);
    if (scaleMul != 0) {
        esc1.x *= scaleMul->x;
        esc1.y *= scaleMul->y;
    }
    const tHUDDef* endDef = &defs[idx2];
    endDef->getPos(pos2);
    endDef->getScale(esc2);
    if (scaleMul != 0) {
        esc2.x *= scaleMul->x;
        esc2.y *= scaleMul->y;
    }
    size1.x = extent.W * esc1.x;
    size1.y = extent.H * esc1.y;
    size2.x = extent.W * esc2.x;
    size2.y = extent.H * esc2.y;
    int ax1 = (alignX == 127) ? startDef->pivotX : (signed char)alignX;
    int ay1 = (alignY == 127) ? defs[idx1].pivotY : (signed char)alignY;
    int ax2 = (alignX == 127) ? defs[idx2].pivotX : (signed char)alignX;
    int ay2 = (alignY == 127) ? defs[idx2].pivotY : (signed char)alignY;
    calcElemPos(out1, pos1, size1, scale, ax1, ay1, reflect);
    calcElemPos(out2, pos2, size2, scale, ax2, ay2, reflect);
    dEsc.x = esc2.x - esc1.x;
    dEsc.y = esc2.y - esc1.y;
    {
        t2Vector dOutT;
        t2Vector dOut;
        dOut.x = out2.x - out1.x;
        dOut.y = out2.y - out1.y;
        dOutT.x = dOut.x * blend;
        dOutT.y = dOut.y * blend;
        resPos.x = dOutT.x + out1.x;
        resPos.y = dOutT.y + out1.y;
        resEsc.x = dEsc.x * blend + esc1.x;
        resEsc.y = dEsc.y * blend + esc1.y;
    }
    if (posOff != 0) {
        resPos.x = resPos.x + posOff->x;
        resPos.y = resPos.y + posOff->y;
    }
    if (rect != 0) {
        rect->X = resPos.x;
        rect->Y = resPos.y;
        rect->W = extent.W * resEsc.x;
        rect->H = extent.H * resEsc.y;
    }
    tARGB col;
    if (color == 0) {
        t4Vector startColour;
        t4Vector endColour;
        defs[idx1].getColour(startColour);
        defs[idx2].getColour(endColour);
        endColour.w = 0.0f;
        t4Vector blended = (endColour - startColour) * blend + startColour;
        col = tARGB(blended.w, blended.x, blended.y, blended.z);
    } else {
        col = *color;
        col.A = col.A * (1.0f - blend);
    }
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[26].layer);
    font->Color = col;
    float baseScaleX = font->BaseScale.x;
    float blendScaleX = resEsc.x;
    float blendScaleY = resEsc.y;
    float baseScaleY = font->BaseScale.y;
    font->Scale.y = baseScaleY * blendScaleY;
    font->Scale.x = baseScaleX * blendScaleX;
    font->text(resPos.x, resPos.y, str);
    font->Scale.x = font->BaseScale.x * scale.x;
    font->Scale.y = font->BaseScale.y * scale.y;
}

// Moves v back by half of size (pivot 0) or all of it (pivot above 0).
static inline float alignPos(float v, int pivot, float size)
{
    if (pivot == 0) {
        v -= size * 0.5f;
    } else if (pivot > 0) {
        v -= size;
    }
    return v;
}

// Draws str wrapped to element idx's width (up to five lines of 50 characters, cut with the fefont font at the
// element's scale), stacked from the element's place by its pivots; bit 0 of reflect mirrors x about 640 and,
// without bit 1, flips the x pivot. rect, when given, gets the leftmost x, the top, the widest line and the
// height. PSP name and signature.
void cOVStateHUD1P::renderMultiText(cFont* font, const tHUDDef* defs, int idx, const char* str, int reflect,
                                    tRect* rect)
{
    t2Vector size;
    t2Vector pos;
    t2Vector scale;
    char lines[5][50];
    tARGB colour;
    t2Vector one;
    int count = 0;
    const tHUDDef* def = &defs[idx];
    def->getSize(size, 0);
    def->getPos(pos);
    def->getScale(scale);
    mpFEFont->setScale(scale);
    const char* rest = str;
    while (count < 5 && rest != 0) {
        rest = mpFEFont->textSmartLimit(mpFEFont->Scale.x, rest, size.x, lines[count], 50);
        count++;
    }
    defs[idx].getColour(colour);
    font->setColor(colour);
    float lines_f = count;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[idx].layer);
    float lineHeight = font->MaxCharHeight * font->BaseScale.y * scale.y;
    float height = lineHeight * lines_f;
    float y = alignPos(pos.y, defs[idx].pivotY, height);
    if (rect != 0) {
        rect->X = 65536.0f;
        rect->Y = y;
        rect->W = 0.0f;
        rect->H = height;
    }
    int i = 0;
    if (count > 0) {
        do {
            char* line = lines[i];
            float width = font->textExtent(font->Scale.x, font->Scale.y, line, 0, false);
            float x = pos.x;
            int alignX = defs[idx].pivotX;
            if (reflect & 1) {
                x = 640.0f - x;
                if (!(reflect & 2)) {
                    alignX = -alignX;
                }
            }
            if (alignX == 0) {
                x -= width * 0.5f;
            } else if (alignX > 0) {
                x -= width;
            }
            font->text(x, y, line);
            if (rect != 0) {
                if (x < rect->X) {
                    rect->X = x;
                }
                if (rect->W < width) {
                    rect->W = width;
                }
            }
            y += lineHeight;
        } while (++i < count);
    }
    one.x = 1.0f;
    one.y = 1.0f;
    font->setScale(one);
}

// The unsigned short (wide text) overload of the one above, except that the wrap width is always element 29's.
// Draws str wrapped to element idx's width (up to five lines of 50 characters, cut with the fefont font at the
// element's scale), stacked from the element's place by its pivots; bit 0 of reflect mirrors x about 640 and,
// without bit 1, flips the x pivot. rect, when given, gets the leftmost x, the top, the widest line and the
// height. PSP name and signature.
void cOVStateHUD1P::renderMultiText(cFont* font, const tHUDDef* defs, int idx, const unsigned short* str, int reflect,
                                    tRect* rect)
{
    t2Vector size;
    t2Vector pos;
    t2Vector scale;
    unsigned short lines[5][50];
    tARGB colour;
    t2Vector one;
    int count = 0;
    defs[29].getSize(size, 0);
    const tHUDDef* def = &defs[idx];
    def->getPos(pos);
    def->getScale(scale);
    mpFEFont->setScale(scale);
    const unsigned short* rest = str;
    while (count < 5 && rest != 0) {
        rest = mpFEFont->textSmartLimit(mpFEFont->Scale.x, rest, size.x, lines[count], 50);
        count++;
    }
    defs[idx].getColour(colour);
    font->setColor(colour);
    float lines_f = count;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[idx].layer);
    float lineHeight = font->MaxCharHeight * font->BaseScale.y * scale.y;
    float height = lineHeight * lines_f;
    float y = alignPos(pos.y, defs[idx].pivotY, height);
    if (rect != 0) {
        rect->X = 65536.0f;
        rect->Y = y;
        rect->W = 0.0f;
        rect->H = height;
    }
    int i = 0;
    if (count > 0) {
        do {
            unsigned short* line = lines[i];
            float width = font->textExtent(font->Scale.x, font->Scale.y, line, 0, false);
            float x = pos.x;
            int alignX = defs[idx].pivotX;
            if (reflect & 1) {
                x = 640.0f - x;
                if (!(reflect & 2)) {
                    alignX = -alignX;
                }
            }
            if (alignX == 0) {
                x -= width * 0.5f;
            } else if (alignX > 0) {
                x -= width;
            }
            font->text(x, y, line);
            if (rect != 0) {
                if (x < rect->X) {
                    rect->X = x;
                }
                if (rect->W < width) {
                    rect->W = width;
                }
            }
            y += lineHeight;
        } while (++i < count);
    }
    one.x = 1.0f;
    one.y = 1.0f;
    font->setScale(one);
}

} // namespace ssx::online::ssx3::game
