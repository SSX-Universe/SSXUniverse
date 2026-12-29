// What a rider's effects are drawn with, by the game's names (render/graphicsman.h, visualfx/fxloader.h). This file is ours:
// nothing is drawn here, it is written down for the engine to draw (RiderSpray), which sorts out depth and alpha by itself. The
// two lists of numbers are copied from SSX Tricky's decomp (render/graphicstypes.h).
#ifndef RIDE_RENDER_GRAPHICSMAN_H
#define RIDE_RENDER_GRAPHICSMAN_H

#include "riding.h"
#include "math/vector2.h"
#include "render/graphicstypes.h"

#include <vector>

namespace ssx::online::tricky::ride {
struct tParticleEmitter;

// How what is drawn is blended with the picture (our names; the values from cGSPacket::setAlpha). S is the new colour, A its
// alpha, D the picture and F the value given to SetFixAlpha.
enum eGMBlendMode {
    GM_BLEND_OPAQUE = 0, // S
    GM_BLEND_KEEP = 1, // D: only the depth and the alpha are drawn
    GM_BLEND_SCALE = 2, // D * A
    GM_BLEND_ALPHA = 3, // S * A + D * (1 - A)
    GM_BLEND_DARKEN = 4, // D * (1 - A)
    GM_BLEND_ADD = 5, // S * A + D
    GM_BLEND_INVERT = 6, // (D - S) * A
    GM_BLEND_SUBTRACT = 7, // D - S * A
    GM_BLEND_BRIGHTEN = 8, // D * (1 + A)
    GM_BLEND_ALPHA_FIXED = 9, // S * F + D * (1 - F)
    GM_BLEND_ADD_FIXED = 10, // S * F + D
};

// cEffectsLoader::Textures, after their names in data/textures/particle.ssh.
enum tEffectTexture {
    FXTEX_PART, FXTEX_SNFL, FXTEX_CLOD, FXTEX_SPRY, FXTEX_HALO, FXTEX_BRK1, FXTEX_BRK2, FXTEX_BRK3, FXTEX_NDL1,
    FXTEX_NDL2, FXTEX_SWD1, FXTEX_SWD2, FXTEX_SWP1, FXTEX_SWP2, FXTEX_CNF1, FXTEX_CNF2, FXTEX_BLB1, FXTEX_BLB2,
    FXTEX_STR1, FXTEX_STR2, FXTEX_STR3, FXTEX_NOIS, FXTEX_STRK, FXTEX_TRAL, FXTEX_EX06, FXTEX_EX07, FXTEX_EX08,
    FXTEX_EX09, FXTEX_LENS, FXTEX_BLNK, FXTEX_MIP1_8H, FXTEX_MIP1, FXTEX_MIP2, FXTEX_BEAM, FXTEX_FOG0, FXTEX_SPEC,
    FXTEX_ENVR, FXTEX_EXLM, FXTEX_COUNT,
};

enum { GM_CLAMP_REPEAT = 0, GM_CLAMP_EDGE = 1 };
enum { DRAW_LAYER_TERRAIN, DRAW_LAYER_WORLD };

struct tBxVertex {
    float U = 0.0f;
    float V = 0.0f;
    float Q = 1.0f;
    unsigned int R = 0, G = 0, B = 0, A = 0; // 128 is 1
    t4Vector Position;
    t4Vector Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f); // how far it came in the last step, for pictures between two
};

// What a rider throws up and trails, as it was drawn. Pictures are tEffectTextures, places in cm.
struct tThrown {
    struct tPuff {
        int Texture;
        t4Vector Position, Moved;
        float Size; // from the middle to an edge
        t2Vector Corner0, Corner1; // of the picture: the lower left on the screen, the upper right
        float Colour[4]; // r, g, b, a
        eGMBlendMode Blend;
        float Tall = 1.0f; // the height for the width
        int Viewer = -1; // the rider whose player alone sees it
    };
    struct tRibbon {
        int Texture;
        int First, Count; // in Edges: one on each side in turn
        eGMBlendMode Blend;
        bool Repeats;
        bool OnGround; // drawn with the course, before anybody in it
        int Viewer;
    };
    std::vector<tPuff> Puffs;
    std::vector<tBxVertex> Edges;
    std::vector<tRibbon> Ribbons;
};

class cGraphicsMan {
public:
    // Descriptive names: what is drawn from here on goes there; how far it came in the last step.
    void drawTo(tThrown* to) { To = to; }
    void setViewer(int rider) { Viewer = rider; } // only their player sees what is drawn from here on; -1 for everybody
    void setMoved(const t4Vector& moved) { Moved = moved; }
    void clearMoved() { Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f); }

    void SetTexture(int texture, int) { Texture = texture; }
    void SetTextureClamp(int clamp, int) { Repeats = clamp == GM_CLAMP_REPEAT; }
    void SetBlendMode(int blend) { Blend = static_cast<eGMBlendMode>(blend); }
    int GetDrawLayer() const { return Layer; }
    void SetDrawLayer(int layer) { Layer = layer; }

    // A picture that faces the eye.
    void DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1, const tARGB& colour);
    // A strip of triangles.
    void DrawMenuStrip(int count, const tBxVertex* vertices, int);
    void RenderParticleEmitter(const tParticleEmitter& emitter);

private:
    tThrown* To = 0;
    int Viewer = -1;
    int Texture = -1;
    bool Repeats = true;
    eGMBlendMode Blend = GM_BLEND_ALPHA;
    int Layer = DRAW_LAYER_WORLD;
    t4Vector Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
};

class cEffectsLoader {
public:
    cEffectsLoader()
    {
        for (int i = 0; i < FXTEX_COUNT; i++) {
            Textures[i] = i;
        }
    }
    int Textures[FXTEX_COUNT];
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_RENDER_GRAPHICSMAN_H */
