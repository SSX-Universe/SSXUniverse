// What the ports share for the pictures of a controller's buttons that the player chose (the host API's button_pictures
// and button_picture, the launcher's Controls > Button prompts).
//
// A game keeps its own pictures and draws them as ever. Where a rectangle it draws shows one of them, the port puts the
// host's picture there instead: a texture of its own past the game's ids, as large as its shape allows in that rectangle.
// So nothing moves on the screen, and the player can change their mind while the game runs.
#pragma once

#include <stdint.h>
#include <string.h>

#include "ssx/host/host_api.h"

namespace port {

// The host's (host/module.cpp).
uint32_t button_pictures();
bool button_picture(int button, uint32_t width, uint32_t height, uint8_t* rgba);

struct ButtonPrompts {
    static const int kFirstTexture = 16100; // host textures past both games' own ids, one for each button
    static_assert(kFirstTexture + SSX_BUTTON_COUNT <= 16300, "SSX 3's glow and SSX Tricky's film have theirs from there");

    // Shoulder buttons are wide. More pixels than any prompt has on the screen; the host makes the smaller levels.
    static const uint32_t kHeight = 128;
    static uint32_t width(int button) { return button >= SSX_BUTTON_LEFT_SHOULDER && button <= SSX_BUTTON_RIGHT_TRIGGER ? 224 : 128; }

    uint32_t revision = 0;
    signed char state[SSX_BUTTON_COUNT] = {}; // 0 not asked for yet, 1 the host has it, -1 there is none

    // Once a frame: whether the player wants other pictures than the game's.
    bool begin_frame()
    {
        const uint32_t now = button_pictures();
        if (now != revision) {
            revision = now;
            memset(state, 0, sizeof(state));
        }
        return revision != 0;
    }

    // Makes sure the host has a button's texture. Command is told to put a texture command in the frame, and room(bytes)
    // gives memory for its pixels that lasts as long as the frame does. False: the game's own picture stays.
    template <class Room, class Command>
    bool ensure(int button, Room room, Command command)
    {
        if (revision == 0 || button < 0 || button >= SSX_BUTTON_COUNT) return false;
        if (state[button] == 0) {
            const uint32_t w = width(button);
            uint8_t* pixels = room((size_t)w * kHeight * 4);
            state[button] = button_picture(button, w, kHeight, pixels) ? 1 : -1;
            if (state[button] > 0) {
                for (size_t i = 3; i < (size_t)w * kHeight * 4; i += 4) pixels[i] = (uint8_t)((pixels[i] * 128 + 127) / 255); // the PS2's alpha
                SsxGfxTextureCommand c = {};
                c.op = SSX_GFX_TEXTURE_CREATE;
                c.id = kFirstTexture + button;
                c.width = (int32_t)w;
                c.height = (int32_t)kHeight;
                c.mipmaps = 1;
                command(c);
                c.op = SSX_GFX_TEXTURE_UPLOAD;
                c.pixels = pixels;
                command(c);
            }
        }
        return state[button] > 0;
    }

    // A place in the game's picture (0..1 across it) as one in the texture, which keeps its shape in the middle of a
    // rectangle that is `aspect` times as wide as it is high on the player's screen.
    static void fit(int button, float aspect, float& u, float& v)
    {
        const float own = (float)width(button) / (float)kHeight;
        if (aspect <= 0.0f) return;
        if (aspect > own) u = 0.5f + (u - 0.5f) * aspect / own;
        else v = 0.5f + (v - 0.5f) * own / aspect;
    }

    // A draw's texturing, for a draw that shows a button.
    static void set(SsxGfxDraw& d, int button)
    {
        d.texture0 = kFirstTexture + button;
        d.texture1 = -1;
        d.lightmap = 0;
        d.combine = SSX_GFX_COMBINE_MODULATE;
        d.texture_alpha = 1;
        d.linear_min = d.linear_mag = 1;
        d.mipmap = 1;
        d.wrap_u = d.wrap_v = SSX_GFX_WRAP_CLAMP;
    }
};

} // namespace port
