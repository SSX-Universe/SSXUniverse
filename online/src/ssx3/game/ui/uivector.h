// Copied from SSX 3 (the decomp's src/ui/uivector.h).
#ifndef UI_UIVECTOR_H
#define UI_UIVECTOR_H

#include "fe/hudgraphics.h"
#include "ui/uithing.h"
#include "ui/uianimation.h"
#include "bx/bxvertex.h"

namespace ssx::online::ssx3::game {

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

// A vector shape's record in the screen data (PSP layout); the triangle list follows it.
struct tUIVector : public tUIBaseObject {
    /* 0x20 */ char mNumVertices;
    /* 0x21 */ char mNumTriangles;
    /* 0x22 */ char mFlags;
    /* 0x23 */ char mPad;
};

// A vector-drawn UI element. Only what decompiled code uses is declared.
class cUIVector : public cUIThing {
public:
    // Out of line at 0x3A64F8 (July 17 .gnu.linkonce.t.__9cUIVector). Declared before tAttrVector: there retail
    // calls the tAttrVector constructor instead of inlining it.
    cUIVector() : cUIThing(0, 0) {}
    // Names from the PSP build. Size 4.
    struct tAttrVector {
        tAttrVector()
        {
            mFill = 0;
            mLoop = 0;
            mNumVertices = 0;
        }

        unsigned int mFill : 1;
        unsigned int mLoop : 1;
        unsigned int mNumTriangles : 15;
        unsigned int mNumVertices : 15;
    };

    cUIVector(cUIScreen* screen, cUIThing* parent);
    ~cUIVector();
    void update(unsigned short ev);
    virtual void render2D(float x, float y);
    virtual void setUIData(tUIBaseObject* data);
    virtual void setColour(const tARGB& colour);
    virtual void setChannelData(unsigned short channel, float value);
    virtual void setChannelDataKCP(unsigned int numChannels, short* data);
    virtual void getSize(t3Vector& size);
    virtual void setSize(const t3Vector& size);
    virtual char getType();

    /* 0x74 */ tAttrVector mAttrVector;
    /* 0x78 */ unsigned char* mpTriangles;
    /* 0x7C */ tARGB* mpVertexColour;
    /* 0x80 */ t3Vector* mpVertexPosition;
    /* 0x84 */ t3Vector* mpVertexPositionRender;
    /* 0x88 */ t2Vector* mpUV;
    /* 0x8C */ tBxVertex* mpVertices;
};

// Inline bodies (their out-of-line copies are in inline/uivector_3A64F8).
inline char cUIVector::getType()
{
    return 0x18;
}

} // namespace ssx::online::ssx3::game

#endif /* UI_UIVECTOR_H */
