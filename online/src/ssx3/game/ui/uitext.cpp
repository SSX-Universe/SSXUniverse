// Copied from SSX 3 (the decomp's src/ui/uitext.cpp).
#include "fe/hudworld.h"
#include "render/font.h"
#include "ui/uitext.h"
#include "ui/uiengine.h"
#include "ui/uiscreen.h"
#include "render/font.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

// The new-line character (small data); its real name isn't known.
unsigned short gUSTRBackSlash = '\\';

inline cUIText::tAttrText::tAttrText()
{
    mShadow = 1;
    mUnicode = 0;
    mStaticColour = 0;
    mDisabledColour = 0;
    mEllipses = 0;
    mFont = 0;
}

// (fe/all_in_one_fe.cpp)
tARGB gStaticColour(0.5f, 0.0f, 0.0f, 0.0f);
static const t2Vector gTextShadowOffset(2.0f, 2.0f);

// Widens a NUL-terminated byte string to 16-bit characters. ONLINE: bytes above 127 are letters as well.
void UIAsciiToUnicode(unsigned short* dest, const char* src)
{
    for (; *src != 0; src++, dest++) {
        *dest = static_cast<unsigned char>(*src);
    }
    *dest = 0;
}

cUIText::cUIText(cUIScreen* screen, cUIThing* parent) : cUIThing(screen, parent)
{
    mNumLines = 0;
    mpLineOffset = 0;
    mStringID = 0;
    mpString = 0;
    mStringSize = 0;
    mLineSize = 0;
    mStaticColour = gStaticColour;
    mDisabledColour = gStaticColour;
}

void cUIText::setUIData(tUIBaseObject* data)
{
    cUIThing::setUIData(data);
    tUIText* textData = static_cast<tUIText*>(data);
    setFontIndex(textData->mFontID);
    setShadow(textData->mBools1 & 1);
    setUnicodeStringByID(textData->mStringID);
    if (hasShadow()) {
        tARGB colour;
        colour.A = textData->mSColour.a * (1.0f / 255.0f);
        colour.R = textData->mSColour.r * (1.0f / 255.0f);
        colour.G = textData->mSColour.g * (1.0f / 255.0f);
        colour.B = textData->mSColour.b * (1.0f / 255.0f);
        setShadowColour(&colour);
    }
}

cFont* cUIText::getFont()
{
    cUIEngine* engine = getScreen()->getEngine();
    if (engine) {
        return engine->getFontInterface()->getFont(mAttrText.mFont);
    }
    return 0;
}

// Looks the string up again in the current language.
void cUIText::updateLocale()
{
    if (mStringID == 0) {
        return;
    }
    cUILocaleInterface* locale = getScreen()->getEngine()->getLocaleInterface();
    if (locale == 0) {
        return;
    }
    unsigned short* string = locale->getStringByHash(mStringID);
    if (string) {
        if (isWrap() || isEllipses()) {
            setUnicodeStringWrap(string);
        } else {
            setUnicodeStringPrivate(string);
        }
    }
    setCached(true);
}

// Draws the text at its position plus the parent's offset, one line at a time. Lines that don't fit are cut short
// with "..." when the ellipses flag is set.
void cUIText::render2D(float x, float y)
{
    if (!mpString || !isCached()) {
        updateLocale();
    }
    if (!mpString) {
        return;
    }
    cFont* font = getFont();
    if (!font) {
        return;
    }
    t2Vector scale(mScale.x, mScale.y);
    font->setScale(scale);
    if (isStatic() && getUseStaticColour()) {
        font->Color = mStaticColour;
    } else if (!isEnabled() && getUseDisabledColour()) {
        font->Color = mDisabledColour;
    } else {
        font->Color = mColour;
    }
    if (hasShadow()) {
        tARGB colour = mShadowColour;
        colour.A = mColour.A;
        font->ShadowColor = colour;
        font->setShadowOffset(gTextShadowOffset);
    } else {
        font->clearShadowOffset();
    }
    HUDWorld->Graphics.SetDrawLayer(getDrawLayer() + 9);
    t3Vector position;
    position.z = 0.0f;
    position.x = mPosition.x + x;
    position.y = mPosition.y + y;
    int line = 0;
    if (mNumLines > 0) do {
        unsigned short* string = line ? mpLineOffset[line] : mpString;
        tRect bounds;
        font->textExtent(scale.x, scale.y, string, &bounds, false);
        line++;
        t3Vector size(bounds.W, mScale.y * font->getMaxCharHeight(), 0.0f);
        t3Vector textPosition = position;
        applyPivot(&textPosition, size);
        position.y += font->getMaxCharHeight() * scale.y + 3.0f;
        if (mColumnWidth > 0.0f) { // ONLINE
            float middle = position.x + mColumnWidth * 0.5f;
            unsigned short part[32];
            int length = 0;
            for (const unsigned short* c = string;; c++) {
                if (*c != '\t' && *c != 0) {
                    if (length < 31) {
                        part[length++] = *c;
                    }
                    continue;
                }
                part[length] = 0;
                font->textExtent(scale.x, scale.y, part, &bounds, false);
                font->text(middle - bounds.W * 0.5f, textPosition.y, part);
                middle += mColumnWidth;
                length = 0;
                if (*c == 0) {
                    break;
                }
            }
            continue;
        }
        font->text(textPosition.x, textPosition.y, string);
    } while (line < mNumLines);
}

void cUIText::deleteText()
{
    mNumLines = 0;
    if (mpLineOffset)
    {
        delete[] mpLineOffset;
        mpLineOffset = 0;
    }
    if (mpString)
    {
        delete[] mpString;
        mpString = 0;
    }
}

char cUIText::getNumTextLines()
{
    if (!mpString)
    {
        return 0;
    }
    int lines = 1;
    unsigned short* c = mpString;
    while (*c)
    {
        unsigned short c0 = c[0];
        unsigned short c1 = c[1];
        if (c0 == gUSTRBackSlash && c1 == gUSTRBackSlash)
        {
            c += 2;
            lines++;
        }
        else if (c0 == '\r')
        {
            c++;
            lines++;
        }
        else
        {
            c++;
        }
    }
    return lines;
}

const char* cUIText::getAsciiString() const
{
    if (!isUnicode())
    {
        return (const char*)mpString;
    }
    return 0;
}

const unsigned short* cUIText::getUnicodeString() const
{
    if (isUnicode())
    {
        return mpString;
    }
    return 0;
}

void cUIText::setAsciiString(const char* string)
{
    mStringID = 0;
    setAsciiStringPrivate(string);
}

void cUIText::setAsciiStringPrivate(const char* string)
{
    setCached(true);
    setUnicode(false);
    int length = static_cast<int>(strlen(string)) + 1;
    if (length < 0x200)
    {
        unsigned short unicode[512];
        UIAsciiToUnicode(unicode, string);
        setUnicodeStringPrivate(unicode);
    }
}

// Breaks the string at spaces so each line fits the widget's width. Two backslashes already end a line.
void cUIText::setUnicodeStringWrap(const unsigned short* string)
{
    setCached(true);
    cFont* font = getFont();
    if (font) {
        int length = USTR_length(string);
        int lastSpace = -1;
        float width = 0.0f;
        int i = 0;
        unsigned short* text = new unsigned short[length + 1];
        USTR_copy(text, string);
        while (i < length) {
            if (text[i] == gUSTRBackSlash && text[i + 1] == gUSTRBackSlash) {
                lastSpace = -1;
                width = 0.0f;
                i += 2;
            } else {
                width += font->charAdvance(text[i]) * mScale.x;
                if (text[i] == ' ') {
                    lastSpace = i;
                }
                if (mSize.x < width && lastSpace >= 0) {
                    text[lastSpace] = '\r';
                    i = lastSpace;
                    width = 0.0f;
                    lastSpace = -1;
                }
                i++;
            }
        }
        setUnicodeStringPrivate(text);
        delete[] text;
    }
}

void cUIText::setUnicodeString(const unsigned short* string)
{
    mStringID = 0;
    setUnicodeStringPrivate(string);
}

// Copies the string and splits it into lines at the line breaks.
void cUIText::setUnicodeStringPrivate(const unsigned short* string)
{
    setCached(true);
    setUnicode(true);
    deleteText();

    int length = USTR_length(string);
    if (length > 800) {
        return;
    }
    mStringSize = length + 1;
    mpString = new unsigned short[length + 1];
    USTR_copy(mpString, string);

    mNumLines = getNumTextLines();
    if (mNumLines > 1) {
        unsigned short** lines = new unsigned short*[mNumLines];
        mLineSize = mNumLines;
        mpLineOffset = lines;
        lines[0] = mpString;
        int line = 1;
        unsigned short* c = mpString;
        while (*c) {
            unsigned short c0 = c[0];
            unsigned short c1 = c[1];
            if (c0 == gUSTRBackSlash && c1 == gUSTRBackSlash) {
                *c = 0;
                c += 2;
                lines[line++] = c;
            } else if (c0 == '\r') {
                *c = 0;
                c++;
                lines[line++] = c;
            } else {
                c++;
            }
        }
    }
}

void cUIText::setUnicodeStringByID(unsigned int stringID)
{
    mStringID = stringID;
    setCached(false);
}

// The text's width and height at its scale (zero with no string or font); refreshes the string first if needed.
void cUIText::getTextExtent(t3Vector& size)
{
    if (mpString == 0 || !isCached()) {
        updateLocale();
    }
    cFont* font = getFont();
    if (mpString && font) {
        tRect rect;
        font->textExtent(mScale.x, mScale.y, mpString, &rect, false);
        size.x = rect.W;
        size.y = rect.H;
    } else {
        size = t3Vector::Zero;
    }
}

void cUIText::narrow(float room)
{
    t3Vector scale, size;
    getScale(scale);
    scale.x = scale.y;
    setScale(scale);
    getTextExtent(size);
    if (size.x > room) {
        scale.x *= room / size.x;
        setScale(scale);
    }
}

// The number of lines the string takes, laid out again first unless it is cached.
int cUIText::getNumLinesOfString()
{
    if (mpString == 0 || !isCached()) {
        updateLocale();
    }
    return mNumLines;
}

} // namespace ssx::online::ssx3::game
