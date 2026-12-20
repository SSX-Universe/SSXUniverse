// Copied from SSX 3 (the decomp's src/ui/uiengine.h).
#ifndef UI_UIENGINE_H
#define UI_UIENGINE_H

#include "fe/hudgraphics.h"
#include "ui/uistatestack.h"
#include "ui/uianimation.h"

namespace ssx::online::ssx3::game {

class cUIEngine;
class cUIState;
class cUIScreen;
class cFont;

struct cUIFontEntry {
    cUIFontEntry() : mHashID(0), mpFileName(0), mpFont(0) {}
    cFont* getFont() { return mpFont; }
    unsigned int getHashName() const { return mHashID; }
    const char* getFileName() const { return mpFileName; }
    void setFont(cFont* font) { mpFont = font; }
    void setHashName(unsigned int hashName) { mHashID = hashName; }
    void setFileName(const char* pFileName) { mpFileName = pFileName; }

    /* 0x0 */ unsigned int mHashID;
    /* 0x4 */ const char* mpFileName;
    /* 0x8 */ cFont* mpFont;
};

class cUIFontInterface {
public:
    cUIFontInterface() : mFontCount(0), mpEngine(0), mpFontPath(0), mpFontExt(0) {}
    cFont* getFont(unsigned char index) { return mFontEntry[index].getFont(); }
    cFont* getFontByHashName(unsigned int hashName);
    void setFont(char index, cFont* font) { mFontEntry[index].setFont(font); }

    /* 0x04 */ cUIFontEntry mFontEntry[4];
    /* 0x34 */ char mFontCount;
    /* 0x38 */ cUIEngine* mpEngine;
    /* 0x3C */ char* mpFontPath;
    /* 0x40 */ char* mpFontExt;
};

// Localised string lookup used by the UI. Size 0x8, vtable pointer at 0x4. The virtual order is from the
// PSP build's declarations and the July 17 prototype's vtable (slot 2 = setDisplayMode); PS2 code
// confirms slot 4 (getStringByHash).
class cUILocaleInterface {
public:
    // Display option flags.
    struct tAttrLocale {
        tAttrLocale();

        // The PSP build declares bits 0-4 as bit fields: mLocaleTest, mObjPivot, mTextBox, mTextNumChar and
        // mTextRefresh.
        char mFlags;
    };

    cUILocaleInterface() : mDisplayMode(0), mLanguage(0), mNumLanguages(0) {}
    virtual ~cUILocaleInterface() {}
    virtual void setDisplayMode(char mode);
    virtual void setLanguage(char language);
    virtual unsigned short* getStringByHash(unsigned int hash);
    // getStringByIndex is cFELocale's own virtual: retail's vtable here ends with getStringByHash.

    /* 0x0 */ char mDisplayMode;
    /* 0x1 */ char mLanguage;
    /* 0x2 */ char mNumLanguages;
    /* 0x3 */ tAttrLocale mAttrLocale;
    // vtable pointer at 0x4
};

class cUIInput;
class cUISoundInterface;

// The overlays\' pictures. ONLINE: ../../hud.cpp reads them.
class cUITextureBank {
public:
    cTextureElement* getElementByHashname(unsigned int hash)
    {
        for (cTextureElement& e : Elements) {
            if (e.mHashID == hash) {
                e.Used = true;
                return &e;
            }
        }
        Missing = true;
        return &Nothing;
    }

    std::vector<cTextureElement> Elements;
    bool Missing = false; // whether something was looked for that isn't there
    cTextureElement Nothing;
};

// The game's hooks into the UI engine. Size 0x8, vtable pointer at 0x4; virtual order from the PSP build's
// declarations.
class cUICustomInterface {
public:
    cUICustomInterface(cUIEngine* engine) : mpEngine(engine) {}
    virtual ~cUICustomInterface() {}
    virtual void onUpdate() {}
    virtual bool onScreenEvent(cUIScreen* screen, unsigned int event) { return false; }
    virtual cUIState* getNextState(cUIState* state, int id) { return 0; }
    virtual cUIState* getPrevState(cUIState* state, int id) { return 0; }

    /* 0x0 */ cUIEngine* mpEngine;
    // vtable pointer at 0x4
};

// One screen of a .lui file, unpacked.
struct tUIScreenData {
    unsigned int mHashName;
    std::vector<char> mData;
};

// The UI engine. Size 0x70. Only the members used by decompiled code are declared.
class cUIEngine {
public:
    cUIEngine();
    void render2D();
    void render3D(); // PSP name
    void update();
    cUIFontInterface* getFontInterface() { return mpFontInterface; }
    void setFontInterface(cUIFontInterface* fontInterface) { mpFontInterface = fontInterface; } // PSP name
    void setInput(cUIInput* input) { mpInput = input; } // PSP name
    void setLocaleInterface(cUILocaleInterface* locale) { mpLocaleInterface = locale; } // PSP name
    void setSoundInterface(cUISoundInterface* sound) { mpSound = sound; } // PSP name
    cUILocaleInterface* getLocaleInterface() { return mpLocaleInterface; }
    cUIScreen* addScreenByHashName(cUIState* state, unsigned int hashName, cUIScreen* screen);
    cUICustomInterface* getCustomInterface() { return mpCustomInterface; }
    cUIAnimationBank* getAnimBank() { return &mAnimBank; }
    cUIStateStack* getStateStack() { return &mStateStack; }
    cTextureElement* getElement(unsigned int hash) { return mTextureBank.getElementByHashname(hash); }

    /* 0x00 */ cUICustomInterface* mpCustomInterface;
    // ONLINE: ../../screens.cpp has taken the file apart and checked that it is sound.
    std::vector<tUIScreenData> Screens;
    std::vector<char> Animations;
    /* 0x08 */ cUIFontInterface* mpFontInterface;
    /* 0x0C */ cUIInput* mpInput;
    /* 0x10 */ cUILocaleInterface* mpLocaleInterface;
    /* 0x14 */ cUISoundInterface* mpSound;
    /* 0x18 */ cUIStateStack mStateStack;
    /* 0x50 */ cUIAnimationBank mAnimBank;
    /* 0x58 */ cUITextureBank mTextureBank;
};

// Mode 2 turns on the text character-count option.
inline void cUILocaleInterface::setDisplayMode(char mode)
{
    mDisplayMode = mode;
}

inline void cUILocaleInterface::setLanguage(char language)
{
    mLanguage = language;
}

inline cUILocaleInterface::tAttrLocale::tAttrLocale()
{
    mFlags = 0;
}

inline unsigned short* cUILocaleInterface::getStringByHash(unsigned int hash)
{
    return 0;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UIENGINE_H */
