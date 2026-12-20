// Copied from SSX 3 (the decomp's src/ui/uiicon.h).
#ifndef UI_UIICON_H
#define UI_UIICON_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"

namespace ssx::online::ssx3::game {

class cTextureElement;

// An icon's record in the screen data (PSP layout).
struct tUIIcon : public tUIBaseObject {
    /* 0x20 */ unsigned int mIconFlags; // bits 0-1: rotation; bit 2: flip
    /* 0x24 */ unsigned int mTextureID; // the texture's name hash
    /* 0x28 */ unsigned short mTiledU;  // hundredths
    /* 0x2A */ unsigned short mTiledV;
};

// A UI element that draws a texture from the engine's texture bank. The PSP build has the members 0xC
// bytes further on. Only the members used by decompiled code are declared.
class cUIIcon : public cUIThing {
public:
    // PSP name; its constructor is out of line (inline/ovstatehud_21CBA0).
    struct tAttrIcon {
        tAttrIcon();
        unsigned char mIconTiled : 1;
        unsigned char mIconFlip : 1;
        unsigned char mIconRotate : 2;
    };

    cUIIcon() : cUIThing(0, 0) {}
    virtual ~cUIIcon() {}
    virtual char getType() { return 0x11; }
    virtual void setUIData(tUIBaseObject* data);
    virtual void render2D(float x, float y);

    // Inline in the PSP build too.
    cUIIcon(cUIScreen* screen, cUIThing* parent) : cUIThing(screen, parent)
    {
        mTextureID = -1;
        mpTextureElem = 0;
    }

    void setTextureByHashValue(int hashValue);
    void setTileUV(float u, float v) { mTileUV = t2Vector(u, v); } // PSP name
    void setElement(const cTextureElement* element)
    {
        mTextureID = -1;
        mpTextureElem = element;
    }

    void setTexture(int textureID)
    {
        mTextureID = textureID;
        mpTextureElem = 0;
    }
    // PSP and July 17 names.
    bool isTiled() const { return mAttrIcon.mIconTiled; }
    void setTiled(bool tiled) { mAttrIcon.mIconTiled = tiled; }
    bool isIconFlip() const { return mAttrIcon.mIconFlip; }
    void setIconFlip(bool flip) { mAttrIcon.mIconFlip = flip; }
    bool isIconRotate() const { return mAttrIcon.mIconRotate != 0; }
    void setIconRotate(bool rotate) { mAttrIcon.mIconRotate = rotate; }
    const cTextureElement* getElement() const { return mpTextureElem; }
    int getTexture() const { return mTextureID; }
    t2Vector getTileUV() { return mTileUV; }            // PSP and July 17 name
    void setTileUV(t2Vector uv) { mTileUV = uv; }      // PSP and July 17 name

    /* 0x74 */ tAttrIcon mAttrIcon;
    /* 0x78 */ int mTextureID;
    /* 0x7C */ const cTextureElement* mpTextureElem;
    /* 0x80 */ t2Vector mTileUV;
};

inline cUIIcon::tAttrIcon::tAttrIcon()
{
    mIconTiled = false;
    mIconFlip = false;
    mIconRotate = 0;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UIICON_H */
