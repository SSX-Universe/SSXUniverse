// Copied from SSX 3 (the decomp's src/inline/ovstatehud_21CBA0.cpp).
#include "fe/ovstatehud.h"

#include "bx/hashname.h"
#include "confman/cfm_sav.h"
#include "confman/cmfe.h"
#include "eamath.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// The HUD's deferred code at the end of the front-end unity unit (after fe/all_in_one_fe2's initialiser): the
// cOVStateHUD1P and standings screens' constructors and destructors, header inline copies (pragma
// ovstateeventresults.h) and the HUD render helpers GCC emitted out of line here. cOVStateHUD1P's own code is
// fe/ovstatehud (0x1E92A8).

cOVStateHUD1P::~cOVStateHUD1P()
{
}

void cFont::textf(float x, float y, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vtextf(x, y, format, args);
}

// Sets a vertex position's z and w (an inline call: retail walks a second pointer to the positions).
static inline void setZW(t4Vector& v, float z, float w)
{
    v.z = z;
    v.w = w;
}

// Places a quad's four vertices (top left, top right, bottom left, bottom right).
static inline void setQuadPos(tBxVertex* vertices, float x0, float y0, float x1, float y1)
{
    vertices[0].p.x = x0;
    vertices[0].p.y = y0;
    vertices[1].p.x = x1;
    vertices[1].p.y = y0;
    vertices[2].p.x = x0;
    vertices[2].p.y = y1;
    vertices[3].p.x = x1;
    vertices[3].p.y = y1;
}

void cOVStateHUD1P::renderBar(float fill, float sx, float sy, const tHUDDef* defs, char element, int set,
                                  const tBarConfig* bar, const tARGB& colour, int flags, tRect* rect)
{
    t2Vector hudPos;
    t2Vector at;
    t2Vector size;
    t2Vector scale;
    t2Vector one;
    cTextureElement** textures = mpBoostElem[set];
    const tHUDDef* def = &defs[element];
    def->getPos(hudPos);
    def->getSize(size, 0);
    def->getScale(scale);
    scale.x *= sx;
    scale.y *= sy;
    size.x *= scale.x;
    size.y *= scale.y;
    scale.y *= bar->partScale;
    one.x = 1.0f;
    one.y = 1.0f;
    calcElemPos(at, hudPos, size, one, def->pivotX, def->pivotY, flags);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(def->layer);
    tBxVertex vertices[4];
    for (int i = 0; i < 4; i++) {
        vertices[i].a = static_cast<int>(colour.A * 128.0f);
        vertices[i].r = static_cast<int>(colour.R * 128.0f);
        vertices[i].g = static_cast<int>(colour.G * 128.0f);
        vertices[i].b = static_cast<int>(colour.B * 128.0f);
        vertices[i].one = 1.0f;
        setZW(vertices[i].p, 0.0f, 1.0f);
    }
    if (fill == 1.0f) {
        if (rect != 0) {
            rect->X = at.x;
            rect->Y = at.y;
            rect->W = size.x;
            rect->H = size.y;
        }
        at.y += size.y;
        {
            cTextureElement* texture = textures[2];
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
            float height = scale.y * 23.0f;
    vertices[0].u = texture->mLeft;
    vertices[0].v = texture->mTop;
    vertices[1].u = texture->mRight;
    vertices[1].v = texture->mTop;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            setQuadPos(vertices, at.x, at.y - height, at.x + size.x, at.y);
            HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
            at.y -= height;
        }
        {
            cTextureElement* texture = textures[1];
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
            float height = scale.y * 23.0f;
    vertices[0].u = texture->mLeft;
    vertices[0].v = texture->mTop;
    vertices[1].u = texture->mRight;
    vertices[1].v = texture->mTop;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            for (int i = 0; i < bar->numMidSegments; i++) {
                setQuadPos(vertices, at.x, at.y - height, at.x + size.x, at.y);
                HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
                at.y -= height;
            }
        }
        {
            cTextureElement* texture = textures[0];
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
    vertices[0].u = texture->mLeft;
    vertices[0].v = texture->mTop;
    vertices[1].u = texture->mRight;
    vertices[1].v = texture->mTop;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            setQuadPos(vertices, at.x, at.y - scale.y * 31.0f, at.x + size.x, at.y);
            HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
        }
    } else {
        float bottom = at.y + size.y;
        float top = at.y + size.y * (1.0f - fill);
        if (rect != 0) {
            rect->X = at.x;
            rect->H = bottom - top;
            rect->W = size.x;
            rect->Y = top;
        }
        {
            cTextureElement* texture = textures[2];
            float height = scale.y * 23.0f;
            float y = bottom - height;
            float v = texture->mTop;
            bool clipped = y <= top;
            if (clipped) {
                v = v + (texture->mBottom - v) * (top - y) / height;
                y = top;
            }
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
    vertices[0].u = texture->mLeft;
    vertices[0].v = v;
    vertices[1].u = texture->mRight;
    vertices[1].v = v;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            setQuadPos(vertices, at.x, y, at.x + size.x, bottom);
            HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
            bottom = y;
            if (clipped) {
                return;
            }
        }
        {
            cTextureElement* texture = textures[1];
            float height = scale.y * 23.0f;
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
    vertices[0].u = texture->mLeft;
    vertices[0].v = texture->mTop;
    vertices[1].u = texture->mRight;
    vertices[1].v = texture->mTop;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            for (int i = 0; i < bar->numMidSegments; i++) {
                float y = bottom - height;
                bool last = y <= top;
                if (last) {
                    float v = texture->mTop + (texture->mBottom - texture->mTop) * (top - y) / height;
                    vertices[0].v = v;
                    vertices[1].v = v;
                    y = top;
                }
                setQuadPos(vertices, at.x, y, at.x + size.x, bottom);
                HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
                bottom = y;
                if (last) {
                    return;
                }
            }
        }
        {
            cTextureElement* texture = textures[0];
            float height = scale.y * 31.0f;
            float y = bottom - height;
            float v = texture->mTop;
            bool clipped = y <= top;
            if (clipped) {
                v = v + (texture->mBottom - v) * (top - y) / height;
                y = top;
            }
            HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
    vertices[0].u = texture->mLeft;
    vertices[0].v = v;
    vertices[1].u = texture->mRight;
    vertices[1].v = v;
    vertices[2].u = texture->mLeft;
    vertices[2].v = texture->mBottom;
    vertices[3].u = texture->mRight;
    vertices[3].v = texture->mBottom;
            setQuadPos(vertices, at.x, y, at.x + size.x, bottom);
            HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
        }
    }
}

void cOVStateHUD1P::renderWipeoutMeter(const tHUDDef* defs, const tBarConfig* bar, float fill, int idx, bool help,
                                       t2Vector& scaleMul, float alpha)
{
    t2Vector hudPos;
    t2Vector scale;
    if (help) {
        tARGB colour;
        defs[kHUD_WipeOutRecoverMeterHelp].getPos(hudPos);
        defs[kHUD_WipeOutRecoverMeterHelp].getScale(scale);
        defs[kHUD_WipeOutRecoverMeterHelp].getColour(colour);
        drawTextPictLine(&mTextRecoverHelp, hudPos, scale, colour, defs[kHUD_WipeOutRecoverMeterHelp].pivotX,
                         defs[kHUD_WipeOutRecoverMeterHelp].pivotY);
    }
    t2Vector size;
    t2Vector at;
    t2Vector tmp;
    defs[kHUD_WipeOutRecoverMeter].getPos(hudPos);
    defs[kHUD_WipeOutRecoverMeter].getSize(size, 0);
    defs[kHUD_WipeOutRecoverMeter].getScale(scale);
    scale.x *= scaleMul.x;
    scale.y *= scaleMul.y;
    size.x *= scale.x;
    size.y *= scale.y;
    tmp.x = 1.0f;
    tmp.y = 1.0f;
    calcElemPos(at, hudPos, size, tmp, defs[kHUD_WipeOutRecoverMeter].pivotX, defs[kHUD_WipeOutRecoverMeter].pivotY,
                idx);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_WipeOutRecoverMeter].layer);
    tBxVertex vertices[4];
    for (int i = 0; i < 4; i++) {
        vertices[i].a = static_cast<int>(alpha * 128.0f);
        vertices[i].r = 0x80;
        vertices[i].g = 0x80;
        vertices[i].b = 0x80;
        vertices[i].one = 1.0f;
    }
    {
        cTextureElement* texture = mpGenTexElem[18];
        tmp.x = scale.x * 20.0f;
        tmp.y = scale.y * 20.0f;
        t2Vector iconPos;
        iconPos.x = at.x;
        iconPos.y = at.y + (size.y - tmp.y) * 0.5f;
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        vertices[0].u = texture->mLeft;
        vertices[0].v = texture->mTop;
        vertices[1].u = texture->mRight;
        vertices[1].v = texture->mTop;
        vertices[2].u = texture->mLeft;
        vertices[2].v = texture->mBottom;
        vertices[3].u = texture->mRight;
        vertices[3].v = texture->mBottom;
        vertices[0].p = t4Vector(iconPos.x, iconPos.y, 0.0f, 1.0f);
        vertices[1].p = t4Vector(iconPos.x + tmp.x, iconPos.y, 0.0f, 1.0f);
        vertices[2].p = t4Vector(iconPos.x, iconPos.y + tmp.y, 0.0f, 1.0f);
        vertices[3].p = t4Vector(iconPos.x + tmp.x, iconPos.y + tmp.y, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
    }
    float gap = tmp.x + scale.x * 3.0f;
    at.x += gap;
    size.x -= gap;
    tmp = at;
    float capWidth = scale.x * (bar->partScale * 9.0f);
    {
        cTextureElement* texture = mpGenTexElem[16];
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        vertices[0].u = texture->mLeft;
        vertices[0].v = texture->mTop;
        vertices[1].u = texture->mRight;
        vertices[1].v = texture->mTop;
        vertices[2].u = texture->mLeft;
        vertices[2].v = texture->mBottom;
        vertices[3].u = texture->mRight;
        vertices[3].v = texture->mBottom;
        vertices[0].p = t4Vector(at.x, at.y, 0.0f, 1.0f);
        vertices[1].p = t4Vector(at.x + capWidth, at.y, 0.0f, 1.0f);
        vertices[2].p = t4Vector(at.x, at.y + size.y, 0.0f, 1.0f);
        vertices[3].p = t4Vector(at.x + capWidth, at.y + size.y, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
        at.x += capWidth;
    }
    if (bar->numMidSegments > 0) {
        cTextureElement* texture = mpGenTexElem[17];
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        float midWidth = size.x - (capWidth + capWidth);
        vertices[0].u = texture->mLeft;
        vertices[0].v = texture->mTop;
        vertices[1].u = texture->mRight;
        vertices[1].v = texture->mTop;
        vertices[2].u = texture->mLeft;
        vertices[2].v = texture->mBottom;
        vertices[3].u = texture->mRight;
        vertices[3].v = texture->mBottom;
        vertices[0].p = t4Vector(at.x, at.y, 0.0f, 1.0f);
        vertices[1].p = t4Vector(at.x + midWidth, at.y, 0.0f, 1.0f);
        vertices[2].p = t4Vector(at.x, at.y + size.y, 0.0f, 1.0f);
        vertices[3].p = t4Vector(at.x + midWidth, at.y + size.y, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
        at.x += midWidth;
    }
    {
        cTextureElement* texture = mpGenTexElem[16];
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        vertices[0].u = texture->mRight;
        vertices[0].v = texture->mTop;
        vertices[1].u = texture->mLeft;
        vertices[1].v = texture->mTop;
        vertices[2].u = texture->mRight;
        vertices[2].v = texture->mBottom;
        vertices[3].u = texture->mLeft;
        vertices[3].v = texture->mBottom;
        vertices[0].p = t4Vector(at.x, at.y, 0.0f, 1.0f);
        vertices[1].p = t4Vector(at.x + capWidth, at.y, 0.0f, 1.0f);
        vertices[2].p = t4Vector(at.x, at.y + size.y, 0.0f, 1.0f);
        vertices[3].p = t4Vector(at.x + capWidth, at.y + size.y, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(4, vertices, 0);
        at.x += capWidth;
    }
    if (fill <= 0.0f) {
        return;
    }
    static t2Vector inset(3.0f, 3.0f);
    t2Vector border;
    border.x = inset.x * scale.x;
    border.y = inset.y * scale.y;
    t2Vector fillSize;
    fillSize.x = (size.x - (border.x + border.x)) * fill;
    fillSize.y = size.y - (border.y + border.y);
    tARGB colour = kWipeoutRecoverFillColour;
    colour.A *= alpha;
    tmp.x += border.x;
    tmp.y += border.y;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_WipeOutRecoverMeter].layer + 1);
    t2Vector one;
    one.x = 1.0f;
    one.y = 1.0f;
    renderQuad(tmp, fillSize, one, colour);
}

// The place elements: [0]-[5] the digits, [6] the suffix, [7] the slash and [8] the rider count (unnamed table in
// .data; see docs/unnamed_symbols.md).

// Element 24 places the digit-and-suffix box. While rankAnimFrame >= 0 first place pulses in size and the other
// places fade in; while rankGlowFrame >= 0 the glow is drawn round the digit and the suffix one layer lower.
void cOVStateHUD1P::renderRank(const tHUDDef* defs, tHUDRiderInfo* info, int flags)
{
    t2Vector scale;
    tARGB colour;
    t2Vector elemScale;
    t2Vector pos;
    t2Vector suffixSize;
    t2Vector digitSize;
    t2Vector boxSize;
    t2Vector at;
    tARGB totalColour;
    t2Vector totalSize;
    t2Vector suffixAt;
    scale.x = 1.0f;
    scale.y = 1.0f;
    float grow = 1.0f;
    cHUDRider* rider = HUDWorld->Race.Riders[info->rider];
    if (HUDWorld->Race.NumberOfRidersAllocated > 6) { // PORT: there are only pictures for six places
        char place[16];
        snprintf(place, sizeof(place), "%d/%d", rider->RaceRanking + 1, HUDWorld->Race.NumberOfRidersAllocated);
        defs[kHUD_Rank].getPos(pos);
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_Rank].layer);
        mpHUDFont->setColor(tARGB(1.0f, 1.0f, 1.0f, 1.0f));
        mpHUDFont->text(pos.x, pos.y, place);
        return;
    }
    HUDWorld->Layout->Places[rider->RaceRanking].getColour(colour);
    float frame = info->rankAnimFrame;
    if (frame >= 0.0f) {
        if (rider->RaceRanking == 0) {
            grow = cSinCosTable::gSinCosTable[static_cast<int>(frame * 12.566371f * (256.0f / EA::Math::kPi)) & 0x1FF] *
                   cfm_sav::FE_HUD_Rank_kRankChangeScaleChangeMax *
                       (1.0f - frame * frame) +
                   grow;
        } else {
            colour.A *= frame * 0.5f + 0.5f;
        }
    }
    defs[kHUD_Rank].getScale(elemScale);
    defs[kHUD_Rank].getPos(pos);
    HUDWorld->Layout->Places[6].getSize(suffixSize, 0);
    suffixSize.x *= elemScale.x;
    suffixSize.y *= elemScale.y;
    HUDWorld->Layout->Places[rider->RaceRanking].getSize(digitSize, mpNumWhite[rider->RaceRanking]);
    digitSize.x *= elemScale.x;
    digitSize.y *= elemScale.y;
    boxSize.x = digitSize.x + suffixSize.x;
    boxSize.y = digitSize.y;
    calcElemPos(at, pos, boxSize, scale, defs[kHUD_Rank].pivotX, defs[kHUD_Rank].pivotY, flags);
    at.x += digitSize.x;
    at.y += suffixSize.y;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_Rank].layer);
    HUDWorld->Layout->Places[7].getColour(totalColour);
    HUDWorld->Layout->Places[7].getSize(totalSize, 0);
    totalSize.x *= elemScale.x;
    totalSize.y *= elemScale.y;
    renderBitmap(mpNumSlash, at, totalSize, scale, totalColour);
    at.x += totalSize.x;
    HUDWorld->Layout->Places[8].getColour(totalColour);
    HUDWorld->Layout->Places[8].getSize(totalSize, 0);
    renderBitmap(mpNumWhite[HUDWorld->Race.NumberOfRidersAllocated - 1], at, totalSize, elemScale, totalColour);
    if (grow != 1.0f) {
        digitSize.x *= grow;
        digitSize.y *= grow;
        suffixSize.x *= grow;
        suffixSize.y *= grow;
        boxSize.x *= grow;
        boxSize.y *= grow;
    }
    calcElemPos(at, pos, boxSize, scale, defs[kHUD_Rank].pivotX, defs[kHUD_Rank].pivotY, flags);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_Rank].layer);
    renderBitmap(mpNumWhite[rider->RaceRanking], at, digitSize, scale, colour);
    signed char ordinal = rider->RaceRanking < 4 ? rider->RaceRanking : 3;
    suffixAt = at;
    suffixAt.x += digitSize.x;
    renderBitmap(mpNumOrdinal[ordinal], suffixAt, suffixSize, scale, colour);
    if (info->rankGlowFrame >= 0.0f) {
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_Rank].layer - 1);
        renderGlow(colour, at, digitSize, info->rankGlowFrame, cfm_sav::FE_HUD_Rank_kRankGlowDimScale, cfm_sav::FE_HUD_Rank_kRankGlowDimScale, 0.5f, 1.0f);
        renderGlow(colour, suffixAt, suffixSize, info->rankGlowFrame, cfm_sav::FE_HUD_Rank_kRankGlowDimScale, cfm_sav::FE_HUD_Rank_kRankGlowDimScale, 0.5f, 1.0f);
    }
}

float cOVStateHUD1P::calcElemPosX(float x, float width, float scale, int align, int flags)
{
    int side = align;
    if (flags & 1) {
        side = -align;
        if (flags & 2) {
            side = align;
        }
        x = 640.0f - x;
    }
    if (side == 0) {
        x -= scale * width * 0.5f;
    } else if (side > 0) {
        x -= scale * width;
    }
    return x;
}

float cOVStateHUD1P::calcElemPosY(float y, float height, float scale, int align)
{
    if (align == 0) {
        y -= scale * height * 0.5f;
    } else if (align > 0) {
        y -= scale * height;
    }
    return y;
}

void cOVStateHUD1P::renderGlow(tARGB colour, t2Vector pos, t2Vector size, float phase, float sx, float sy,
                           float alphaMin, float alphaMax)
{
    float range = alphaMax - alphaMin;
    colour.A = colour.A * (alphaMin + (phase > 1.0f ? range * (2.0f - phase) : range * phase));
    float dw = size.x * (sx - 1.0f);
    float dh = size.y * (sy - 1.0f);
    pos.x -= dw * 0.5f;
    pos.y -= dh * 0.5f;
    size.x += dw;
    size.y += dh;
    int id = mGlow.mSourceShape;
    sDrawState* ds = HUDWorld->Graphics.m_pCurrentDrawState;
    ds->m_textureState.m_texid[0] = id;
    t2Vector* p = &pos;
    if (size.x > 72.0f) {
        float mid = (mGlow.mLeft + mGlow.mRight) * 0.5f;
        float edge = 36.0f;
        renderGlowStrip(colour, *p, edge, size.y, mGlow.mLeft, mGlow.mTop, mid, mGlow.mBottom);
        p->x += edge;
        renderGlowStrip(colour, *p, size.x - 72.0f, size.y, mid, mGlow.mTop, mid, mGlow.mBottom);
        p->x += size.x - 72.0f;
        renderGlowStrip(colour, *p, edge, size.y, mid, mGlow.mTop, mGlow.mRight, mGlow.mBottom);
    } else {
        renderGlowStrip(colour, *p, size.x, size.y, mGlow.mLeft, mGlow.mTop, mGlow.mRight, mGlow.mBottom);
    }
}

void cOVStateHUD1P::renderGlowStrip(const tARGB& colour, t2Vector& pos, float width, float height, float u0, float v0,
                                  float u1, float v1)
{
    if (height > 72.0f) {
        tBxVertex verts[8];
        for (int i = 0; i < 8; i++) {
            verts[i].a = static_cast<int>(colour.A * 128.0f);
            verts[i].r = static_cast<int>(colour.R * 128.0f);
            verts[i].g = static_cast<int>(colour.G * 128.0f);
            verts[i].b = static_cast<int>(colour.B * 128.0f);
            verts[i].one = 1.0f;
            if (i & 1) {
                verts[i].u = u1;
            } else {
                verts[i].u = u0;
            }
        }
        float mid = (v0 + v1) * 0.5f;
        verts[0].v = v0;
        verts[1].v = v0;
        verts[2].v = mid;
        verts[3].v = mid;
        verts[4].v = mid;
        verts[5].v = mid;
        verts[6].v = v1;
        verts[7].v = v1;
        verts[0].p = t4Vector(pos.x, pos.y, 0.0f, 1.0f);
        verts[1].p = t4Vector(pos.x + width, pos.y, 0.0f, 1.0f);
        verts[2].p = t4Vector(pos.x, pos.y + 36.0f, 0.0f, 1.0f);
        verts[3].p = t4Vector(pos.x + width, pos.y + 36.0f, 0.0f, 1.0f);
        verts[4].p = t4Vector(pos.x, pos.y + height - 36.0f, 0.0f, 1.0f);
        verts[5].p = t4Vector(pos.x + width, pos.y + height - 36.0f, 0.0f, 1.0f);
        verts[6].p = t4Vector(pos.x, pos.y + height, 0.0f, 1.0f);
        verts[7].p = t4Vector(pos.x + width, pos.y + height, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(8, verts, 0);
    } else {
        tBxVertex verts[4];
        for (int i = 0; i < 4; i++) {
            verts[i].a = static_cast<int>(colour.A * 128.0f);
            verts[i].r = static_cast<int>(colour.R * 128.0f);
            verts[i].g = static_cast<int>(colour.G * 128.0f);
            verts[i].b = static_cast<int>(colour.B * 128.0f);
            verts[i].one = 1.0f;
            if (i & 1) {
                verts[i].u = u1;
            } else {
                verts[i].u = u0;
            }
        }
        verts[0].v = v0;
        verts[1].v = v0;
        verts[2].v = v1;
        verts[3].v = v1;
        verts[0].p = t4Vector(pos.x, pos.y, 0.0f, 1.0f);
        verts[1].p = t4Vector(pos.x + width, pos.y, 0.0f, 1.0f);
        verts[2].p = t4Vector(pos.x, pos.y + height, 0.0f, 1.0f);
        verts[3].p = t4Vector(pos.x + width, pos.y + height, 0.0f, 1.0f);
        HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
    }
}

// 93.39%, see docs/problematic_functions.md.

// The letter's element is 30 + 2 * idx (with mode set, the mirrored order below) and its background the next one.
void cOVStateHUD1P::renderUberChar(const tHUDDef* defs, tHUDRiderInfo* info, int mode, int idx, t2Vector& scale,
                                   const t2Vector& bkgdScale, int kind, int layer)
{
    if (idx < 0 || idx >= 9) { // ONLINE: there is no more to light
        return;
    }
    t2Vector one(1.0f, 1.0f);
    int order[9] = {36, 34, 32, 30, 46, 44, 42, 40, 38};
    char text[2] = "*";
    t2Vector pos;
    t2Vector size;
    t2Vector at;
    tARGB colour;
    signed char element;
    if (mode == 0) {
        element = idx * 2 + 30;
    } else {
        element = order[idx];
    }
    colour.A = 0.4f;
    colour.R = 1.0f;
    colour.G = 1.0f;
    colour.B = 1.0f;
    tARGB* c = &colour;
    if (kind == 2) {
        defs[element].getColour(*c);
    }
    text[0] = kpUberSuperLetters[idx];
    defs[element].getPos(pos);
    defs[element].getSize(size, 0);
    calcElemPos(at, pos, size, scale, defs[element].pivotX, defs[element].pivotY, mode);
    float& sx = scale.x;
    float& sy = scale.y;
    sx = sx * (1.0f / 18.0f) * size.x;
    sy = sy * (1.0f / 18.0f) * size.y;
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[element].layer + layer);
    mpHUDFont->Color = colour;
    mpHUDFont->setScale(scale);
    mpHUDFont->text(at.x, at.y, text);
    mpHUDFont->setScale(one);
    if (kind != 0) {
        int bkgdElement = element + 1;
        const tHUDDef* bkgd = &defs[bkgdElement];
        bkgd->getPos(pos);
        bkgd->getSize(size, 0);
        size.x *= bkgdScale.x;
        size.y *= bkgdScale.y;
        calcElemPos(at, pos, size, one, defs[element].pivotX, defs[element].pivotY, mode);
        bkgd->getColour(*c);
        mpHUDFont->Color = colour;
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(bkgd->layer + layer);
        renderBitmap(mpGenTexElem[0], at, size, one, *c);
        if (kind == 2 && info->uberGlowFrame >= 0.0f) {
            int under = layer - 1;
            HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(bkgd->layer + under);
            renderGlow(info->uberGlowColour, at, size, info->uberGlowFrame, 3.4f, 3.4f, cfm_sav::FE_HUD_Boost_kUberGlowAlphaMin,
                          cfm_sav::FE_HUD_Boost_kUberGlowAlphaMax);
        }
    }
}

// The icon colours by count (1 to 5); runtime-initialised tARGB globals in .bss, descriptive names.

void cOVStateHUD1P::renderTrickLevel(const tHUDDef* defs, int count, int flags, const t2Vector* pos,
                                  const t2Vector* scaleMul, float alpha)
{
    if (count > 0) {
        count = ps2_min(count, 5);
        tARGB colours[5] = {kTrickColourLevel1, kTrickColourLevel2, kTrickColourLevel3, kTrickColourLevel4, kTrickColourLevel5};
        t2Vector hudPos;
        t2Vector at;
        t2Vector texSize;
        t2Vector scale;
        t2Vector size;
        defs[kHUD_TrickLevel].getPos(hudPos);
        defs[kHUD_TrickLevel].getSize(texSize, mpGenTexElem[3]);
        defs[kHUD_TrickLevel].getScale(scale);
        if (scaleMul != 0) {
            scale.x *= scaleMul->x;
            scale.y *= scaleMul->y;
        }
        if (pos == 0) {
            size.x = texSize.x * count + (count - 1) * 2.0f;
            size.y = texSize.y;
            calcElemPos(at, hudPos, size, scale, defs[kHUD_TrickLevel].pivotX, defs[kHUD_TrickLevel].pivotY, flags);
        } else {
            at = *pos;
            at.x -= (texSize.x * count + (count - 1) * 2.0f) * scale.x * 0.5f;
            at.y -= texSize.y * scale.y * 0.5f;
        }
        HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(defs[kHUD_TrickLevel].layer);
        float step = (texSize.x + 2.0f) * scale.x;
        tARGB colour = colours[count - 1];
        colour.A *= alpha;
        for (int i = 0; i < count; i++) {
            renderBitmap(mpGenTexElem[3], at, texSize, scale, colour);
            at.x += step;
        }
    }
}

// The "fini" banner with the rider's final time (hh:mm:ss in the timed modes) or score centred under it, or the
// "timeup" banner alone.
void cOVStateHUD1P::renderFinishMessage(const tHUDDef* defs, tHUDRiderInfo* info, int flags, bool timeUp)
{
    t2Vector scale;
    t2Vector at;
    t2Vector hudPos;
    t2Vector size;
    t2Vector elemScale;
    tARGB colour;
    char text[64];
    tARGB textColour;
    int element = kHUD_Finish;
    cHUDRider* rider = HUDWorld->Race.Riders[info->rider];
    cTextureElement* texture = mpGenTexElem[8];
    if (timeUp) {
        texture = mpGenTexElem[2];
        element = kHUD_TimeExpired;
    }
    const tHUDDef& def = defs[element];
    scale.x = 1.0f;
    scale.y = 1.0f;
    def.getPos(hudPos);
    def.getSize(size, texture);
    def.getScale(elemScale);
    size.x *= elemScale.x;
    size.y *= elemScale.y;
    calcElemPos(at, hudPos, size, scale, def.pivotX, def.pivotY, flags);
    def.getColour(colour);
    HUDWorld->Graphics.CurrentDrawState()->setDrawLayer(def.layer);
    renderBitmap(texture, at, size, scale, colour);
    if (!timeUp) {
        if (HUDWorld->Race.Knocks[0]) {
            snprintf(text, sizeof(text), "%s", HUDWorld->Race.Knocks);
        } else if (HUDWorld->Race.ByPoints) { // ONLINE: by the event's kind, and a time is always exact
            snprintf(text, sizeof(text), "%d", HUDWorld->Race.Points);
        } else {
            port_time_text(HUDWorld->Race.TimeMs, text, sizeof(text));
        }
        at.x += size.x * 0.5f;
        at.y += size.y;
        elemScale.x *= cfm_sav::FE_HUD_Finish_kFinishResultsMsgScaleMult;
        elemScale.y *= cfm_sav::FE_HUD_Finish_kFinishResultsMsgScaleMult;
        mpHUDFont->setScale(elemScale);
        textColour = kFinishResultsMsgColour;
        mpHUDFont->Color = textColour;
        mpHUDFont->centertext(at.x, at.y, text);
        mpHUDFont->setScale(scale);
    }
}

void cOVStateHUD1P::renderSpeed(const tHUDDef* defs, cHUDRider* rider, int flags)
{
    tBEOptionDB options = HUDWorld->Options;
    const char* kph = "KM/H";
    const char* mph = "MPH";
    const char* units = kph;
    float speed = ~rider->getVelocity() * 0.036f;
    if (!options.iUseMetricUnits) {
        speed *= 0.621f;
        units = mph;
    }
    t2Vector pos;
    t2Vector scale;
    tARGB colour;
    defs[kHUD_Speed].getPos(pos);
    defs[kHUD_Speed].getScale(scale);
    defs[kHUD_Speed].getColour(colour);
    mpHUDFont->setColor(colour);
    mpHUDFont->setScale(scale);
    tRect rect;
    mpHUDFont->textExtent(units, &rect, false);
    t2Vector at;
    t2Vector size;
    size.x = rect.W;
    size.y = rect.H;
    calcElemPos(at, pos, size, t2Vector(1.0f, 1.0f), defs[kHUD_Speed].pivotX, defs[kHUD_Speed].pivotY, flags);
    mpHUDFont->text(at.x, at.y, units);
    char text[8];
    snprintf(text, sizeof(text), "%d", static_cast<int>(speed + 0.5f));
    // A wider number gets a smaller grow.
    if (strlen(text) >= 3) {
        float grow = cfm_sav::FE_HUD_Speed_kSpeedScaleFontThreeDigit;
        scale.x *= grow;
        scale.y *= grow;
    } else {
        float grow = cfm_sav::FE_HUD_Speed_kSpeedScaleFontOneTwoDigit;
        scale.x *= grow;
        scale.y *= grow;
    }
    mpHUDFont->setScale(scale);
    at.x += size.x * 0.5f;
    at.y -= mpHUDFont->getMaxCharHeight() * scale.y * 0.5f + cfm_sav::FE_HUD_Speed_kSpeedDigitsOffsetY;
    mpHUDFont->centertext(at.x, at.y, text);
    mpHUDFont->setScale(t2Vector(1.0f, 1.0f));
}

// The big radio text colours: lines past the song lines, the first line and the other song lines (runtime-initialised
// tARGB globals in .bss, descriptive names).

// Draws the big radio box at HUD element 60: the background (the left, middle and right pieces of mpGenTexElem[20]
// to [22]), sliding in while mBigRadioBkgdAnimFrame is under 1, then the text lines, the first one in the HUD
// font, aligned by the element's pivotX.
void cOVStateHUD1P::renderBigRadio(const tHUDDef* defs, bool sideways)
{
    t2Vector one;
    tARGB colour;
    t2Vector pos;
    t2Vector scale;
    t2Vector size;
    t2Vector box;
    float invScale = 1.0f;
    const tHUDDef* def = &defs[60];
    one.x = 1.0f;
    one.y = 1.0f;
    def->getPos(pos);
    def->getScale(scale);
    scale.y *= invScale;
    int alignX = def->pivotX;
    int layer = def->layer;
    size = mBigRadioBkgdSize;
    size.y *= invScale;
    calcElemPos(box, pos, size, one, alignX, def->pivotY, 0);
    if (mBigRadioBkgdAnimFrame < 1.0f) {
        float k = 1.0f - mBigRadioBkgdAnimFrame;
        k = k * k;
        if (sideways) {
            box.x -= k * (box.x + 30.0f + size.x + port_ui_margin()); // PORT: from outside the picture
        } else {
            box.y += k * (510.0f - box.y);
        }
    }
    defs[60].getColour(colour);

    {
    tBxVertex verts[4];
    for (int i = 0; i < 4; i++) {
        verts[i].a = 0x80;
        verts[i].r = 0x80;
        verts[i].g = 0x80;
        verts[i].b = 0x80;
        verts[i].one = 1.0f;
    }
    float widths[3] = {42.0f, size.x - 56.0f, 14.0f};
    float bottom = box.y + size.y;
    t2Vector corner = box;
    HUDWorld->Graphics.SetDrawLayer(layer);
    for (int i = 0; i < 3; i++) {
        const float& width = widths[i];
        cTextureElement* texture = mpGenTexElem[20 + i];
        float x1 = corner.x + width;
        verts[0].p = t4Vector(corner.x, corner.y, 0.0f, 1.0f);
        verts[1].p = t4Vector(x1, corner.y, 0.0f, 1.0f);
        verts[2].p = t4Vector(corner.x, bottom, 0.0f, 1.0f);
        verts[3].p = t4Vector(x1, bottom, 0.0f, 1.0f);
        verts[0].u = texture->mLeft;
        verts[0].v = texture->mTop;
        verts[1].u = texture->mRight;
        verts[1].v = texture->mTop;
        verts[2].u = texture->mLeft;
        verts[2].v = texture->mBottom;
        verts[3].u = texture->mRight;
        verts[3].v = texture->mBottom;
        HUDWorld->Graphics.SetTexture(texture->mSourceShape, 0);
        HUDWorld->Graphics.DrawMenuStrip(4, verts, 0);
        corner.x = x1;
    }
    }

    t2Vector noShadow(0.0f, 0.0f);
    mpHUDFont->setScale(scale);
    mpFEFont->setScale(scale * cfm_sav::FE_HUD_BigRadio_kBigRadioInfoTextScaleMult);
    mpHUDFont->setShadowOffset(noShadow);
    mpFEFont->setShadowOffset(noShadow);
    HUDWorld->Graphics.SetDrawLayer(layer + 2);
    box.y += cfm_sav::FE_HUD_BigRadio_kBigRadioBkgdMarginHeight;
    for (int i = 0; i < mBigRadioTextLinesNum; i++) {
        cFont* font = mpFEFont;
        if (i > mBigRadioTextLineSongIndexMax) {
            colour = kBigRadioTextGeneralColour;
        } else if (i == 0) {
            font = mpHUDFont;
            colour = kBigRadioTextHeaderColour;
        } else {
            colour = kBigRadioTextSongColour;
        }
        colour.A *= mBigRadioTextAnimFrame;
        font->setColor(colour);
        if (alignX < 0) {
            font->text(box.x + 20.0f, box.y, mBigRadioText[i].text);
        } else if (alignX > 0) {
            font->text(box.x - 20.0f - mBigRadioText[i].width, box.y, mBigRadioText[i].text);
        } else {
            font->text(box.x + (size.x - mBigRadioText[i].width) * 0.5f, box.y, mBigRadioText[i].text);
        }
        box.y += mBigRadioText[i].height * invScale;
    }
    t2Vector shadow(2.0f, 2.0f);
    mpHUDFont->setShadowOffset(shadow);
    mpFEFont->setShadowOffset(shadow);
}

// From fe/ovstatehiscorelist.cpp.
void cOVStateHUD1P::tHUDDef::getColour(tARGB& colour) const
{
    colour.A = a;
    colour.R = r;
    colour.G = g;
    colour.B = b;
}

void cOVStateHUD1P::tHUDDef::getColour(t4Vector& colour) const
{
    colour.w = a;
    colour.x = r;
    colour.y = g;
    colour.z = b;
}

void cOVStateHUD1P::tHUDDef::getPos(t2Vector& pos) const
{
    pos.x = px + portHUDOffset(px); // PORT: anchors
    pos.y = py;
}

void cOVStateHUD1P::tHUDDef::getSize(t2Vector& size, cTextureElement* texture) const
{
    if (sx >= 0.0f) {
        size.x = sx;
    } else {
        size.x = 0.0f;
        if (texture) {
            size.x = texture->mWidth;
        }
    }
    if (sy >= 0.0f) {
        size.y = sy;
    } else {
        size.y = 0.0f;
        if (texture) {
            size.y = texture->mHeight;
        }
    }
}

void cOVStateHUD1P::tHUDDef::getScale(t2Vector& scale) const
{
    scale.x = xx;
    scale.y = xy;
}

} // namespace ssx::online::ssx3::game
