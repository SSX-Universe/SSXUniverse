// The light halos and the sun, natively: visualfx/ps2lensfx.cpp's part of the game's lens effects.
//
// The game works out where they are on the screen (object/lensfx.cpp). How strong they are goes by how much of a small
// box around the light is in view, for which the PS2 read its z buffer back after each frame. Here the host looks at the
// frame's depth as it draws them (SsxGfxDraw's visible_rect), so nothing is read back and nothing waits.
#include "common.h"
#include "bx/appman.h"
#include "math/vector.h"
#include "math/vector2.h"
#include "render/ps2graphicsman.h"
#include "visualfx/ps2lensfx.h"
#include "realmem.h"

#include "graphics_record.h"

namespace {

using port::gfx::ScreenVertex;

unsigned char to_raw(float value) // 1.0 as the GS's 128
{
    const float raw = value * 128.0f;
    return (unsigned char)(raw <= 0.0f ? 0.0f : (raw >= 255.0f ? 255.0f : raw));
}

struct Light {
    ScreenVertex corners[3 * 64];
    unsigned char rgba[3 * 64][4];
    int count = 0;
    float originX, originY; // the screen's corner around the GS's window centre

    void add(float x, float y, float u, float v, float red, float green, float blue, float alpha)
    {
        if (count >= (int)(sizeof(corners) / sizeof(corners[0]))) return; // more than a sun's rays: there are none
        ScreenVertex& c = corners[count];
        c.x = (x + originX) * 16.0f;
        c.y = (y + originY) * 16.0f;
        c.z = 0.0f; // drawn without a depth test
        c.u = u;
        c.v = v;
        rgba[count][0] = to_raw(red);
        rgba[count][1] = to_raw(green);
        rgba[count][2] = to_raw(blue);
        rgba[count][3] = to_raw(alpha);
        count++;
    }
};

Light make_light()
{
    Light light;
    const cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(cAppMan::TheAppMan->GraphicsMan);
    light.originX = 2048.0f - (float)(graphics->FrameWidth >> 1);
    light.originY = 2048.0f - (float)(graphics->FrameHeight >> 1);
    return light;
}

// A rectangle, its corners in order around it, with the part of the texture from (u, v), all in texels.
struct TexturePart {
    float u0, v0, u1, v1;
    TexturePart(int u, int v, int width, int height, int textureWidth, int textureHeight)
    {
        // Half a texel in, so that its neighbours in the texture don't show at the edges.
        u0 = ((float)u + 0.5f) / (float)textureWidth;
        v0 = ((float)v + 0.5f) / (float)textureHeight;
        u1 = ((float)(u + width) - 0.5f) / (float)textureWidth;
        v1 = ((float)(v + height) - 0.5f) / (float)textureHeight;
    }
};

void add_rectangle(Light& light, const float x[4], const float y[4], const TexturePart& part, float red, float green,
                   float blue, float alpha)
{
    const float u[4] = {part.u0, part.u1, part.u1, part.u0};
    const float v[4] = {part.v0, part.v0, part.v1, part.v1};
    static const int kCorners[6] = {0, 1, 2, 0, 2, 3};
    for (int i : kCorners) light.add(x[i], y[i], u[i], v[i], red, green, blue, alpha);
}

void add_quad(Light& light, const tLensQuad& q, int textureWidth, int textureHeight, float red, float green, float blue,
              float alpha)
{
    const float x[4] = {q.X, q.X + q.W, q.X + q.W, q.X};
    const float y[4] = {q.Y, q.Y, q.Y + q.H, q.Y + q.H};
    add_rectangle(light, x, y, TexturePart(q.U, q.V, q.UW, q.VH, textureWidth, textureHeight), red, green, blue, alpha);
}

port::gfx::SeenBox seen_box(const tLensRect& box, float depth)
{
    port::gfx::SeenBox seen = {box.X, box.Y, box.W, box.H, depth};
    return seen;
}

} // namespace

cLensFXObjNode* createLensFX(int bucket, int flags)
{
    return new ("LensFX", flags) cPS2LensFXObjNode(bucket);
}

cPS2LensFXObjNode::cPS2LensFXObjNode(const int bucket) : cLensFXObjNode(bucket)
{
}

cPS2LensFXObjNode::~cPS2LensFXObjNode()
{
}

// PORT: all of it, as far as the game knows: the host finds out as it draws.
float cPS2LensFXObjNode::sampleZBuffer(tLensRect& sampleRect, tLensRect& box, float z)
{
    return 1.0f;
}

void cPS2LensFXObjNode::beginPacket()
{
}

void cPS2LensFXObjNode::endPacket()
{
}

void cPS2LensFXObjNode::setView(tViewInfo* viewInfo)
{
    ViewInfo = *viewInfo;
    port::gfx::set_scissor(viewInfo->mViewRect.X, viewInfo->mViewRect.Y, viewInfo->mViewRect.W, viewInfo->mViewRect.H);
}

void cPS2LensFXObjNode::endView()
{
    const cPS2GraphicsMan* graphics = static_cast<cPS2GraphicsMan*>(cAppMan::TheAppMan->GraphicsMan);
    port::gfx::set_scissor(0, 0, graphics->FrameWidth, graphics->FrameHeight);
}

void cPS2LensFXObjNode::drawHalo(tLensHalo* halo)
{
    if (!halo->Active) return;
    Light light = make_light();
    const float level = halo->Fade * halo->Visibility;
    for (int i = 0; i < 2; i++) {
        add_quad(light, halo->Quads[i], TextureWidth, TextureHeight, halo->Red, halo->Green, halo->Blue,
                 level * HaloAlphas[i]);
    }
    float x[4], y[4];
    for (int i = 0; i < 4; i++) {
        x[i] = halo->Corners[i].Vector.X;
        y[i] = halo->Corners[i].Vector.Y;
    }
    add_rectangle(light, x, y, TexturePart(halo->U, halo->V, halo->UW, halo->VH, TextureWidth, TextureHeight), halo->Red,
                  halo->Green, halo->Blue, level * HaloAlphas[2]);
    port::gfx::add_light(Texture, seen_box(halo->TestBox, halo->Depth), light.corners, light.rgba, light.count);
}

void cPS2LensFXObjNode::drawSun(tLensSun* sun)
{
    if (!sun->Active) return;
    const port::gfx::SeenBox seen = seen_box(sun->TestBox, sun->Depth);
    Light disc = make_light();
    add_quad(disc, sun->Quad, TextureWidth, TextureHeight, sun->Red, sun->Green, sun->Blue, sun->Visibility * SunAlpha);
    port::gfx::add_light(Texture, seen, disc.corners, disc.rgba, disc.count);

    // The rays: a triangle for each two neighbouring points of the ring, with the centre. Each has one strength, its first
    // point's, fading outwards.
    Light rays = make_light();
    const float level = sun->Visibility * RayAlpha;
    for (int i = 0; i + 1 < sun->NumPoints; i++) {
        const float centre = level * sun->Alphas[i].Centre;
        rays.add(sun->Centre.Vector.X, sun->Centre.Vector.Y, 0.0f, 0.0f, sun->RayRed, sun->RayGreen, sun->RayBlue, centre);
        for (int k = i; k < i + 2; k++) {
            rays.add(sun->Points[k].Vector.X, sun->Points[k].Vector.Y, 0.0f, 0.0f, sun->RayRed, sun->RayGreen,
                     sun->RayBlue, centre * sun->Alphas[k].Edge);
        }
    }
    port::gfx::add_light(-1, seen, rays.corners, rays.rgba, rays.count);
}
