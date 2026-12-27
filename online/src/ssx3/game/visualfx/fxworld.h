// What the copied effects ask of the game's graphics: here they leave a list for the online engine to draw.
#ifndef VISUALFX_FXWORLD_H
#define VISUALFX_FXWORLD_H

#include "common.h"
#include "outside.h"
#include "bx/bxvertex.h"

namespace ssx::online::ssx3::game {

class cDynamicColourEmitter;
class cDynamicEmitter;
struct tParticleEmitter;
class cBoardWakeFX;
class cBoardTrailFX;

// Random numbers for what is only seen (visualfx/splashfx.h), apart from those that decide a ride.
float FXRand(float range);
float FXRand(float lo, float hi);

// The effect textures' numbers start here at the one for the wake.
constexpr int kWakeTexture = 0x38;

// The colour that what a board throws up starts from: the ground's. Ice on another game's course can be a deep blue, which
// SSX 3's never is; what is scraped off it is paler, or it would be darker than the ice it lies on.
tARGB thrownColour(const tARGB& ground, int surface);

// What the microprogram drew of an emitter (the port's graphics_particles.cpp).
void drawParticles(const cDynamicColourEmitter& emitter, tRiderEffects& to);
void drawParticles(const cDynamicEmitter& emitter, tRiderEffects& to);
// What the microprogram drew of a plain emitter, as light on top (the port's RenderParticleEmitter, with the
// sparks' draw state).
void drawSparks(const tParticleEmitter& emitter, tRiderEffects& to);
// A spark's flash: a sprite of the spark texture, as light on top (cGraphicsMan::DrawSprite).
void drawFlash(const t4Vector& at, float size, tRiderEffects& to);
// What DrawMenuStrip drew with an effect texture: a strip of pairs, or one that starts with a single point. The first of
// its pairs (and that point) came as far as `first` in the last step, the others as far as `rest`.
void drawStrip(int texture, int count, const tBxVertex* verts, const t4Vector& first, const t4Vector& rest, bool wraps, bool adds, tRiderEffects& to);
// A sprite of an effect texture as light on top (cGraphicsMan::DrawSprite): its alpha, and how bright.
void drawSprite(int texture, const t4Vector& at, const t4Vector& moved, float size, float alpha, float bright, tRiderEffects& to);
// The effect texture of sparks (gFXShape's "sprk").
constexpr int kSparkTexture = 0x16;
// The ribbons between the wake's strips (the port's RenderBoardWake, graphics_3d.cpp).
void drawBoardWake(const cBoardWakeFX& wake, int lines, float taperStart, float taperStep, tRiderEffects& to);
// The effect texture of board trails (gFXShape's "btrl").
constexpr int kTrailTexture = 0x37;
// A board's trail (renderBoardTrails and the port's RenderMultipleBoardTrails, graphics_3d.cpp) on a course that the game
// doesn't draw: its walls lie on the snow, as there is no groove to see them through.
void drawBoardTrail(const cBoardTrailFX& trail, tRiderEffects& to);

} // namespace ssx::online::ssx3::game

#endif
