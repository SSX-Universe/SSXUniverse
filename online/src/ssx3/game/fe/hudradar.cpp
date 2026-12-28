// Copied from SSX 3 (the decomp's src/fe/hudradar.cpp).
#include "fe/ovstatehud.h"

#include "bx/hashname.h"
#include "confman/cfm_sav.h"
#include "confman/cmfe.h"
#include "eamath.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// fe/hudradar.cpp (July 17 asserts "d:/ssx/code/source/fe/hudradar.cpp" with radarLoc, currRider, riderGraphic,
// pRadarHeader): the radar, its course loading and cHUDRiderPart.

cHUDRiderPart::cHUDRiderPart()
{
    tRect screen(0.0f, 0.0f, 640.0f, 480.0f);
    setRect(screen, screen);
}

cHUDRiderPart::~cHUDRiderPart()
{
}

// The first part to be laid out loads the shared icons and the "fefont" font; every call then lays the part out.
void cHUDRiderPart::layout(const tRect& rect, const tRect& area)
{
    for (int i = 0; i < 11; i++) {
        HUDWorld->RadarIcons[i].Element = HUDWorld->UI.mTextureBank.getElementByHashname(HUDWorld->RadarIcons[i].Hash);
    }
    setRect(rect, area);
}

// Lays the part out in a rectangle: the percentage text at the bottom centre, the bar between the arrow rows, and the
// rectangle itself at 0x20.
void cHUDRiderPart::setRect(const tRect& rect, const tRect& area)
{
    float textHeight;
    if (HUDWorld->FEFont != 0) {
        cFont* font = HUDWorld->FEFont;
        textHeight = (float)font->MaxCharHeight * font->BaseScale.y * 0.6667f;
    } else {
        textHeight = 30.0f;
    }
    float arrowHeight = HUDWorld->RadarIcons[4].Height; // PORT: what D_004C8CA0 is on the PS2
    PercentPos = t2Vector(area.X + area.W * 0.5f, (area.Y + area.H) - textHeight);
    AheadArrowY = area.Y;
    BehindArrowY = area.Y + area.H - textHeight - arrowHeight;
    BarX = area.X + area.W * 0.5f;
    BarTop = area.Y + arrowHeight;
    BarBottom = BehindArrowY;
    ProgressScale = (BehindArrowY - AheadArrowY - arrowHeight) * 0.0001f;
    TrackerRect = area;
    TrackerScale = TrackerRect.H * 0.0001f;
}

// Moves value at most limit away from previous.
static inline float limitStep(float value, float previous, float limit)
{
    float delta = value - previous;
    if (delta > limit) {
        value = previous + limit;
    } else if (delta < -limit) {
        value = previous - limit;
    }
    return value;
}

// The window shows 10000 units of course centred on the viewer.
void cHUDRiderPart::renderProgress(cHUDRider* rider)
{
    if (HUDWorld->TrackerShown == 0) {
        return;
    }
    if (rider == 0) {
        return;
    }
    tRadarMarker* markers = HUDWorld->RadarMarkers.data();
    tRadarCourse* header = &HUDWorld->RadarHeader;
    if (header == 0) {
        return;
    }
    int me = rider->getAIIndex();
    cHUDRace* ai = &HUDWorld->Race;
    float myDistance = HUDWorld->RadarRiderInfo[me].Distance;
    float myPos = HUDWorld->RadarRiderInfo[me].LateralPos;
    int numRiders = ai->NumberOfRidersAllocated;
    for (int i = 0; i < PORT_MAX_RIDERS; i++) {
        if (LastAIIndex != me) {
            HUDWorld->RadarRiderInfo[i].RelLateralValid = 0;
        }
        if (i < numRiders) {
            float offset = HUDWorld->RadarRiderInfo[i].LateralPos - myPos;
            if (offset < -2000.0f) {
                offset = -2000.0f;
            } else if (offset > 2000.0f) {
                offset = 2000.0f;
            }
            if (HUDWorld->RadarRiderInfo[i].RelLateralValid != 0) {
                offset = limitStep(offset, HUDWorld->RadarRiderInfo[i].RelLateral, 46.296299f);
            }
            HUDWorld->RadarRiderInfo[i].RelLateral = offset;
            HUDWorld->RadarRiderInfo[i].RelLateralValid = 1;
        }
    }
    tBxVertex verts[4];
    for (int i = 0; i < 4; i++) {
        verts[i].r = 0x80;
        verts[i].g = 0x80;
        verts[i].b = 0x80;
        verts[i].a = 0x80;
        verts[i].one = 1.0f;
    }
    HUDWorld->Graphics.PushView();
    HUDWorld->Graphics.PushDrawState();
    *HUDWorld->Graphics.CurrentDrawState() = sDrawState::s_defaultDrawState;
    HUDWorld->Graphics.CurrentDrawState()->depthTestMode(2);
    HUDWorld->Graphics.CurrentDrawState()->alphaTestMode(0);
    HUDWorld->Graphics.CurrentDrawState()->alphaTestRef(20);
    HUDWorld->Graphics.CurrentDrawState()->blendMode(5);
    HUDWorld->Graphics.SetView(t4Matrix::Identity);

    float windowStart = myDistance - 5000.0f;
    float windowEnd = windowStart + 10000.0f;
    float done = HUDWorld->RadarRiderInfo[me].Distance / header->CourseLength;
    static tARGB textColour = tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    static tARGB shadowColour = tARGB(1.0f, 0.0f, 0.0f, 0.0f);
    static t2Vector shadowOffset = t2Vector(2.0f, 2.0f);
    char text[16];
    t4Vector corner;
    snprintf(text, sizeof(text), "%d%%", static_cast<int>(done * 100.0f + 0.5f));
    HUDWorld->FEFont->Color = textColour;
    {
        // setScale(0.6667f, 0.6667f) written through references: retail's stores are not struct stores, so the
        // font pointer is loaded again after them (the PSP setScale goes through t2vect::x() and y()).
        cFont* font = HUDWorld->FEFont;
        float& scaleX = font->Scale.x;
        float& scaleY = font->Scale.y;
        scaleX = font->BaseScale.x * 0.6667f;
        scaleY = font->BaseScale.y * 0.6667f;
    }
    HUDWorld->FEFont->ShadowColor = shadowColour;
    HUDWorld->FEFont->ShadowOffset = shadowOffset;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(10);
    HUDWorld->FEFont->centertext(PercentPos.x, PercentPos.y, text);
    HUDWorld->FEFont->setScale(1.0f, 1.0f);

    // Arrows for the riders outside the window: at the top for those ahead, at the bottom (flipped) for those
    // behind.
    tHUDIcon* arrow = &HUDWorld->RadarIcons[4];
    cTextureElement* arrowTexture = arrow->Element;
    for (int i = 0; i < numRiders; i++) {
        float distance = HUDWorld->RadarRiderInfo[i].Distance;
        if (windowStart <= distance && distance <= windowEnd) {
            continue;
        }
        float v0 = arrowTexture->mBottom;
        float v1 = arrowTexture->mTop;
        float y = BehindArrowY;
        float x = BarX + -HUDWorld->RadarRiderInfo[i].RelLateral * 0.0050000004f;
        float halfWidth = arrow->Width * 0.5f;
        if (distance > windowEnd) {
            y = AheadArrowY;
            v0 = arrowTexture->mTop;
            v1 = arrowTexture->mBottom;
        }
        verts[0].u = arrowTexture->mLeft;
        verts[0].v = v0;
        verts[1].u = arrowTexture->mRight;
        verts[1].v = v0;
        verts[2].u = arrowTexture->mLeft;
        verts[2].v = v1;
        verts[3].u = arrowTexture->mRight;
        verts[3].v = v1;
        corner.x = x - halfWidth;
        corner.y = y;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[0].p = corner;
        corner.x = x + halfWidth;
        corner.y = y;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[1].p = corner;
        corner.x = x - halfWidth;
        corner.y = y + arrow->Height;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[2].p = corner;
        corner.x = x + halfWidth;
        corner.y = y + arrow->Height;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[3].p = corner;
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(10);
        HUDWorld->Graphics.SetTexture(arrowTexture->mSourceShape, 0);
        HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
    }

    // The bar, cut short where the window runs past the start or the finish.
    cTextureElement* barTexture = HUDWorld->RadarIcons[0].Element;
    float nearY = BarBottom;
    float farY = BarTop;
    if (header->CourseLength < windowEnd) {
        farY += (windowEnd - header->CourseLength) * ProgressScale;
    }
    if (windowStart < 0.0f) {
        nearY += windowStart * ProgressScale;
    }
    verts[0].u = barTexture->mLeft;
    verts[0].v = barTexture->mTop;
    verts[1].u = barTexture->mRight;
    verts[1].v = barTexture->mTop;
    verts[2].u = barTexture->mLeft;
    verts[2].v = barTexture->mBottom;
    verts[3].u = barTexture->mRight;
    verts[3].v = barTexture->mBottom;
    corner.x = BarX - cfm_sav::FE_HUD_Radar_kRadarLineHalfThicknessPixel;
    corner.y = nearY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[0].p = corner;
    corner.x = BarX + cfm_sav::FE_HUD_Radar_kRadarLineHalfThicknessPixel;
    corner.y = nearY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[1].p = corner;
    corner.x = BarX - cfm_sav::FE_HUD_Radar_kRadarLineHalfThicknessPixel;
    corner.y = farY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[2].p = corner;
    corner.x = BarX + cfm_sav::FE_HUD_Radar_kRadarLineHalfThicknessPixel;
    corner.y = farY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[3].p = corner;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(9);
    HUDWorld->Graphics.SetTexture(barTexture->mSourceShape, 0);
    HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);

    // The part done, as an untextured red strip.
    float doneY = nearY + (farY - nearY) * done;
    corner.x = BarX - 2.7497661f;
    corner.y = nearY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[0].p = corner;
    corner.x = BarX + 2.7497661f;
    corner.y = nearY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[1].p = corner;
    corner.x = BarX - 2.7497661f;
    corner.y = doneY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[2].p = corner;
    corner.x = BarX + 2.7497661f;
    corner.y = doneY;
    corner.z = 0.0f;
    corner.w = 1.0f;
    verts[3].p = corner;
    for (int i = 0; i < 4; i++) {
        verts[i].r = 0x80;
        verts[i].g = 0;
        verts[i].b = 0;
    }
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(10);
    HUDWorld->Graphics.SetTexture(-1, 0);
    HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
    for (int i = 0; i < 4; i++) {
        verts[i].r = 0x80;
        verts[i].g = 0x80;
        verts[i].b = 0x80;
    }

    // The riders in the window (with a 20 pixel margin), clipped to the bar: the viewer, humans and AI riders.
    float margin = 20.0f / ProgressScale;
    float shownStart = windowStart - margin;
    float shownEnd = windowEnd + margin;
    for (int i = 0; i < numRiders; i++) {
        float distance = HUDWorld->RadarRiderInfo[i].Distance;
        if (distance < shownStart) {
            continue;
        }
        if (distance > shownEnd) {
            continue;
        }
        float x = BarX;
        float y = BarBottom - (distance - windowStart) * ProgressScale;
        int layer = 12;
        int icon = 1;
        if (me != i) {
            x -= HUDWorld->RadarRiderInfo[i].RelLateral * 0.0050000004f;
            if (ai->Riders[i]->isHuman()) {
                layer = 13;
                icon = 3;
            } else {
                layer = 14;
                icon = 2;
            }
        }
        tHUDIcon* entry = &HUDWorld->RadarIcons[icon];
        cTextureElement* texture = entry->Element;
        float halfHeight = entry->Height * 0.5f;
        float y0 = y - halfHeight;
        float y1 = y + halfHeight;
        if (BarBottom <= y0) {
            continue;
        }
        if (y1 <= BarTop) {
            continue;
        }
        float v0 = texture->mTop;
        float v1 = texture->mBottom;
        if (y0 < BarTop) {
            v0 = v1 + (v0 - v1) * (y1 - BarTop) / (halfHeight * 2.0f);
            y0 = BarTop;
        } else if (BarBottom < y1) {
            v1 = v0 + (v1 - v0) * (BarBottom - y0) / (halfHeight * 2.0f);
            y1 = BarBottom;
        }
        verts[0].u = texture->mLeft;
        verts[0].v = v0;
        verts[1].u = texture->mRight;
        verts[1].v = v0;
        verts[2].u = texture->mLeft;
        verts[2].v = v1;
        verts[3].u = texture->mRight;
        verts[3].v = v1;
        float halfWidth = entry->Width * 0.5f;
        corner.x = x - halfWidth;
        corner.y = y0;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[0].p = corner;
        corner.x = x + halfWidth;
        corner.y = y0;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[1].p = corner;
        corner.x = x - halfWidth;
        corner.y = y1;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[2].p = corner;
        corner.x = x + halfWidth;
        corner.y = y1;
        corner.z = 0.0f;
        corner.w = 1.0f;
        verts[3].p = corner;
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(layer);
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
    }

    // The course markers in the window.
    if (header->NumMarkers != 0) {
        int showKind1 = 1; // ONLINE: there are only those that give time
        for (int i = 0; i < header->NumMarkers; i++) {
            float distance = markers[i].Distance;
            if (distance < shownStart) {
                continue;
            }
            if (distance > shownEnd) {
                continue;
            }
            if (markers[i].Kind == 1 && !showKind1) {
                continue;
            }
            tHUDIcon* entry = &HUDWorld->RadarIcons[markers[i].Kind + 5];
            cTextureElement* texture = entry->Element;
            float y = BarBottom - (distance - windowStart) * ProgressScale;
            float halfWidth = entry->Width * 0.5f;
            float halfHeight = entry->Height * 0.5f;
            float y0 = y - halfHeight;
            float y1 = y + halfHeight;
            if (BarBottom <= y0) {
                continue;
            }
            if (y1 <= BarTop) {
                continue;
            }
            float v0 = texture->mTop;
            float v1 = texture->mBottom;
            if (y0 < BarTop) {
                v0 = v1 + (v0 - v1) * (y1 - BarTop) / entry->Height;
                y0 = BarTop;
            } else if (BarBottom < y1) {
                v1 = v0 + (v1 - v0) * (BarBottom - y0) / entry->Height;
                y1 = BarBottom;
            }
            verts[0].u = texture->mLeft;
            verts[0].v = v0;
            verts[1].u = texture->mRight;
            verts[1].v = v0;
            verts[2].u = texture->mLeft;
            verts[2].v = v1;
            verts[3].u = texture->mRight;
            verts[3].v = v1;
            corner.x = BarX - halfWidth;
            corner.y = y0;
            corner.z = 0.0f;
            corner.w = 1.0f;
            verts[0].p = corner;
            corner.x = BarX + halfWidth;
            corner.y = y0;
            corner.z = 0.0f;
            corner.w = 1.0f;
            verts[1].p = corner;
            corner.x = BarX - halfWidth;
            corner.y = y1;
            corner.z = 0.0f;
            corner.w = 1.0f;
            verts[2].p = corner;
            corner.x = BarX + halfWidth;
            corner.y = y1;
            corner.z = 0.0f;
            corner.w = 1.0f;
            verts[3].p = corner;
            HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(11);
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
            HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
        }
    }
    HUDWorld->Graphics.PopDrawState();
    HUDWorld->Graphics.PopView();
    LastAIIndex = me;
}

} // namespace ssx::online::ssx3::game
