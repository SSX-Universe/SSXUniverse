// Copied from SSX 3 (the decomp's src/ui/uitext.h).
#ifndef UI_UITEXT_H
#define UI_UITEXT_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"

namespace ssx::online::ssx3::game {

// Inline methods have out-of-line copies in inline/uitext_* (#pragma implementation).

// A text widget. Derives from cUIThing in the PSP build; the base isn't declared yet, so its members are
// padding here. The PS2 offsets are 0xC (attributes) and 0x18 (the rest) lower than the PSP ones.
// Converts an ASCII string to UTF-16 (ui/uiengine).
void UIAsciiToUnicode(unsigned short* dest, const char* src);

class cFont;

// A colour as the UI data stores it. PSP layout.
struct tUIARGB {
    /* 0x0 */ unsigned char a;
    /* 0x1 */ unsigned char r;
    /* 0x2 */ unsigned char g;
    /* 0x3 */ unsigned char b;
};

// The data a cUIText is built from. PSP layout, size 0x2C.
struct tUIText : public tUIBaseObject {
    /* 0x20 */ unsigned char mFontID;
    /* 0x21 */ unsigned char mTypeFlags;
    /* 0x22 */ unsigned char mBools1; // bit 0: shadow
    /* 0x23 */ unsigned char mPad1_tUIText;
    /* 0x24 */ unsigned int mStringID;
    /* 0x28 */ tUIARGB mSColour;
};

class cUIText : public cUIThing {
protected:
    cUIText(); // for the derived classes whose constructors aren't declared yet

public:
    cUIText(cUIScreen* screen, cUIThing* parent);
    virtual ~cUIText() { deleteText(); }
    virtual void setUIData(tUIBaseObject* data);
    virtual void render2D(float x, float y);
    virtual char getType() { return 0x17; }
    virtual void setShadow(bool shadow) { mAttrText.mShadow = shadow != 0; }
    virtual void setUnicode(bool unicode) { mAttrText.mUnicode = unicode != 0; }
    virtual void setUseStaticColour(bool use) { mAttrText.mStaticColour = use != 0; }
    virtual void setUseDisabledColour(bool use) { mAttrText.mDisabledColour = use != 0; }
    virtual void setEllipses(bool ellipses) { mAttrText.mEllipses = ellipses != 0; }

    void setUnicodeStringByID(unsigned int stringID);
    void setFontIndex(unsigned char font) { mAttrText.mFont = font; }
    bool hasShadow() const { return mAttrText.mShadow; }
    void setShadowColour(tARGB* colour) { mShadowColour = *colour; }
    void setStaticColour(tARGB* colour) { mStaticColour = *colour; }
    // One byte of flags.
    struct tAttrText {
        tAttrText(); // out of line (inline/uilistbox_3A65A0); uitext.cpp has its own inline copy

        unsigned char mFont : 2;
        unsigned char mShadow : 1;
        unsigned char mUnicode : 1;
        unsigned char mStaticColour : 1;
        unsigned char mDisabledColour : 1;
        unsigned char mEllipses : 1;
    };

    bool isUnicode() const { return mAttrText.mUnicode; }
    bool getUseStaticColour() const { return mAttrText.mStaticColour; }
    bool getUseDisabledColour() const { return mAttrText.mDisabledColour; }

    cFont* getFont();
    void getTextExtent(t3Vector& size); // the text's width and height (unnamed, see docs/unnamed_symbols.md)
    void deleteText();
    char getNumTextLines();
    // PSP name and return type from its declaration (the PSP build emits no body).
    int getNumLinesOfString();
    void updateLocale();
    bool isEllipses() const { return mAttrText.mEllipses; }
    void setUnicodeStringWrap(const unsigned short* string);
    void setAsciiStringPrivate(const char* string);
    void setUnicodeStringPrivate(const unsigned short* string);
    const char* getAsciiString() const;
    const unsigned short* getUnicodeString() const;
    void setAsciiString(const char* string);
    void setUnicodeString(const unsigned short* string);
    // ONLINE: narrower if it would be wider than that, for words the game doesn't have.
    void narrow(float room);
    // ONLINE: if set, the string's parts between tabs are columns of that width, each part in the middle of its own.
    float mColumnWidth = 0.0f;

    /* 0x74 */ tAttrText mAttrText;
    /* 0x78 */ tARGB mShadowColour;
    /* 0x88 */ tARGB mStaticColour;
    /* 0x98 */ tARGB mDisabledColour;
    /* 0xA8 */ int mNumLines;
    /* 0xAC */ unsigned short** mpLineOffset;
    /* 0xB0 */ unsigned int mStringID;
    /* 0xB4 */ unsigned short* mpString; // a char string unless mAttrText.mUnicode
    /* 0xB8 */ unsigned short mStringSize;
    /* 0xBA */ unsigned short mLineSize;
};

// The default static and disabled text colour (PSP name; cUIText's constructor copies it).
extern tARGB gStaticColour;

// Inline bodies; their out-of-line copies are in inline/uitext_3A5D60.cpp.

// A cUIText built with no screen or parent (for the derived classes whose constructors aren't declared yet): the
// base class constructor with (0, 0) and the attribute byte's constructor; the colours and strings stay unset.
inline cUIText::cUIText() : cUIThing(0, 0)
{
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UITEXT_H */
