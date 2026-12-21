// What the copied effects ask of the game's graphics: here they leave a list for the online engine to draw.
#ifndef VISUALFX_FXWORLD_H
#define VISUALFX_FXWORLD_H

#include "common.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

class cDynamicColourEmitter;
class cDynamicEmitter;
struct tParticleEmitter;
class cBoardWakeFX;

// Random numbers for what is only seen (visualfx/splashfx.h), apart from those that decide a ride.
float FXRand(float range);
float FXRand(float lo, float hi);

// The effect textures' numbers start here at the one for the wake.
constexpr int kWakeTexture = 0x38;

// What the microprogram drew of an emitter (the port's graphics_particles.cpp).
void drawParticles(const cDynamicColourEmitter& emitter, tRiderEffects& to);
void drawParticles(const cDynamicEmitter& emitter, tRiderEffects& to);
// What the microprogram drew of a plain emitter, as light on top (the port's RenderParticleEmitter, with the
// sparks' draw state).
void drawSparks(const tParticleEmitter& emitter, tRiderEffects& to);
// A spark's flash: a sprite of the spark texture, as light on top (cGraphicsMan::DrawSprite).
void drawFlash(const t4Vector& at, float size, tRiderEffects& to);
// The effect texture of sparks (gFXShape's "sprk").
constexpr int kSparkTexture = 0x16;
// The ribbons between the wake's strips (the port's RenderBoardWake, graphics_3d.cpp).
void drawBoardWake(const cBoardWakeFX& wake, int lines, float taperStart, float taperStep, tRiderEffects& to);

} // namespace ssx::online::ssx3::game

#endif
