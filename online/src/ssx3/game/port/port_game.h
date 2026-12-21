// What the port's drawing layer asks of its host (games/ssx3/port/game/port_game.h), as SSX Online answers it: the
// finished frame goes to whoever draws the course (course_picture.h), on the calling thread.
#pragma once

struct SsxGfxFrame;

namespace ssx::online::ssx3::game::port {

// Hands a finished frame on (cPS2GraphicsMan::FlipDisplayBuffers). Returns once it has been taken.
void present_frame(const SsxGfxFrame& frame);

// The shape the picture is shown in (width / height).
float display_aspect();

// The port's run-time switches: all off.
bool& debug_switch(const char* name);

} // namespace ssx::online::ssx3::game::port
