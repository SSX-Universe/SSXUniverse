// What the port's graphics manager (graphics_man.cpp) asks of the host side (host/module.cpp). After SSX 3's
// port/game/graphics_native.h, which grows from here as Tricky's drawing is turned into host commands.
#pragma once

#include <stdint.h>

namespace port {

// Hands the host one frame of width x height, cleared to colour (0x00BBGGRR, as cPS2GraphicsMan keeps
// ScreenClearColour). Blocks until the host has shown it.
void present_cleared_frame(uint32_t colour, unsigned int width, unsigned int height);

} // namespace port
