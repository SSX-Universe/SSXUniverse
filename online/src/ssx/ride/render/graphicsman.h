// What a rider's effects are drawn with, by the game's names (render/graphicsman.h, visualfx/fxloader.h). This file is ours:
// nothing is drawn here, it is written down for the engine to draw (RiderSpray), which sorts out depth and alpha by itself.
#ifndef RIDE1_RENDER_GRAPHICSMAN_H
#define RIDE1_RENDER_GRAPHICSMAN_H

#include "riding.h"
#include "math/vector2.h"

#include <vector>

namespace ssx::online::ssx1::ride {
struct tParticleEmitter;

// A colour with float components, alpha first.
struct tARGB {
    tARGB() {}
    tARGB(float a, float r, float g, float b) : A(a), R(r), G(g), B(b) {}
    float A, R, G, B;
};

enum { FXTEX_COUNT = 64 }; // more than the game's data/textures has; its code goes by their numbers

enum { GM_CLAMP_REPEAT = 0, GM_CLAMP_EDGE = 1 };
enum { GM_ALPHASORT_KEY = 0, GM_ALPHASORT_FIRST = 2 }; // what is behind or in front is the engine's to sort out
enum { GM_ALPHATEST_NONE = 0, GM_ALPHATEST_GREATER = 2 };
enum { GM_DEPTHTEST_GREATER = 0, GM_DEPTHTEST_GEQUAL = 1 };
enum { DRAW_LAYER_TERRAIN, DRAW_LAYER_WORLD };

struct tBxVertex {
    float U = 0.0f;
    float V = 0.0f;
    float Q = 1.0f;
    unsigned int R = 0, G = 0, B = 0, A = 0; // 128 is 1
    t4Vector Position;
    t4Vector Moved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f); // how far it came in the last step, for pictures between two
};

// What a rider throws up and trails, as it was drawn. Pictures are the places in cEffectsLoader::Textures, places in cm.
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

    void BoarderRenderSetTexture(int texture, int) { Texture = texture; }
    void SetTextureClamp(int clamp) { Repeats = clamp == GM_CLAMP_REPEAT; }
    void SetBlendMode(int blend) { Blend = static_cast<eGMBlendMode>(blend); }
    void SetPixelTest(int, int, float) {}
    void SetDepthMask(int) {}
    void SetAlphaSort(int, int) {}
    int getDrawLayer() const { return Layer; }
    void SetDrawLayer(int layer) { Layer = layer; }

    // A picture that faces the eye.
    void DrawSprite(const t4Vector& position, const t2Vector& size, const t2Vector& uv0, const t2Vector& uv1, const tARGB& colour);
    // A strip of triangles.
    void boarderrenderRenderStrip(int count, const tBxVertex* vertices, int);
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
    int get(int index) const { return Textures[index]; }
    int Textures[FXTEX_COUNT];
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_RENDER_GRAPHICSMAN_H */
