// The drawing that the race display's and the overlays' copies ask for, by the game's names. This file is ours, like
// ../outside.h: what is drawn ends up in cHudGraphics's list, which ../../hud.cpp hands on.
// TODO(drawing): the copies name the game's cGraphicsMan and sDrawState (render/graphicsman.h), which the world's
// copies have as they are; until the game's own drawing is copied, the HUD's are these, under names of their own so
// that the two never meet.
#ifndef FE_HUDGRAPHICS_H
#define FE_HUDGRAPHICS_H

#include "outside.h"
#include "bx/bxvertex.h"

#include <string.h>

#include <vector>

namespace ssx::online::ssx3::game {

class cFont;

// 16-bit strings (ustr.h)
using ::strcpy;
static inline int USTR_length(const unsigned short* string)
{
    int length = 0;
    while (string[length] != 0) {
        length++;
    }
    return length;
}
static inline unsigned short* USTR_copy(unsigned short* dest, const unsigned short* source)
{
    for (unsigned short* d = dest; (*d = *source) != 0; d++, source++) {
    }
    return dest;
}
static inline unsigned short* strcpy(unsigned short* dest, const unsigned short* source)
{
    for (unsigned short* d = dest; (*d = *source) != 0; d++, source++) {
    }
    return dest;
}
static inline unsigned short* strcpy(unsigned short* dest, const char* source)
{
    for (unsigned short* d = dest; (*d = static_cast<unsigned char>(*source)) != 0; d++, source++) {
    }
    return dest;
}

// (util/menu.h)
// A picture: a part of a sheet (ui/uiengine.h).
class cTextureElement {
public:
    cTextureElement() : mSourceShape(-1), mWidth(1.0f), mHeight(1.0f), mTop(0.0f), mLeft(0.0f), mRight(1.0f), mBottom(1.0f), mHashID(0) {}
    int mSourceShape;
    float mWidth, mHeight;
    float mTop, mLeft, mRight, mBottom;
    unsigned int mHashID;
    bool Used = false; // whether anything looked for it
};

// Of the drawing only the layer and the picture matter here: the engine draws everything as the HUD wants it.
struct sHudDrawState {
    int getDrawLayer() const { return Layer; }
    void setDrawLayer(int layer) { Layer = layer; }
    void depthTestMode(int) {}
    void alphaTestMode(int) {}
    void alphaTestRef(int) {}
    void blendMode(int) {}
    struct {
        int m_texid[1] = { -1 };
    } m_textureState;
    int Layer = 0;
    static const sHudDrawState s_defaultDrawState;
};
inline const sHudDrawState sHudDrawState::s_defaultDrawState;

struct tHUDQuad {
    enum tShape { kRect, kTriangle, kLine };
    int Texture; // -1 for none
    float X, Y, W, H;
    float U0, V0, U1, V1;
    tARGB Colour;
    int Layer;
    tShape Shape = kRect;
    float Angle = 0.0f; // of a rectangle, turned about its middle, radians
    // The corners of a triangle, or the ends of a line.
    t2Vector Points[3] = {};
    tARGB Colours[3] = {};
};

class cHudGraphics {
public:
    static constexpr int kNothing = -2; // a texture that isn't there: nothing is drawn

    sHudDrawState* CurrentDrawState() { return m_pCurrentDrawState; }
    void PushDrawState() { Kept.push_back(State); }
    void PopDrawState()
    {
        State = Kept.back();
        Kept.pop_back();
    }
    void PushView() {}
    void PopView() {}
    void PushViewport() {}
    void PopViewport() {}
    void SetDefaultDrawState() { State = {}; }
    void SetDepthMask(int) {}
    void SetAlphaSort(int, int) {}
    void SetPixelTest(int, int, int) {}
    void SetBlendMode(int) {}
    void SetTextureClamp(int) {}
    void SetView(const t4Matrix&) {}
    void SetDrawLayer(int layer) { State.Layer = layer; }
    void SetTexture(int texture, int) { State.m_textureState.m_texid[0] = texture; }
    void SetViewportOrthographic(float x, float, float, float, float, float, bool, bool) { Shift = -x; }
    void DrawMenuStrip(int numVertices, const tBxVertex* vertices, int); // every four of them a rectangle
    void RenderIndexedTriList(int numTriangles, int numVertices, const unsigned char* triangles, const t3Vector* positions,
                              const t2Vector* uvs, const tARGB* colours, const t3Vector& offset);
    void RenderLineStrip(int numVertices, const tBxVertex* vertices, int);
    void DrawString3D(const cFont& font, float x, float y, const char* text, float scaleX, float scaleY, float scaleU, float scaleV,
                      const tARGB& colour, float z);
    void DrawString3D(const cFont& font, float x, float y, const unsigned short* text, float scaleX, float scaleY, float scaleU, float scaleV,
                      const tARGB& colour, float z);
    // A picture size (half of it) around position, turned by rotation, drawn count times.
    void DrawRotatedSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1, const tARGB& colour,
                           float rotation, int count);
    void Add(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const tARGB& colour);

    sHudDrawState State;
    sHudDrawState* const m_pCurrentDrawState = &State;
    std::vector<sHudDrawState> Kept;
    float Shift = 0.0f;
    std::vector<tHUDQuad> Quads;
};

} // namespace ssx::online::ssx3::game

#define cGraphicsMan cHudGraphics
#define sDrawState sHudDrawState

#endif // FE_HUDGRAPHICS_H
