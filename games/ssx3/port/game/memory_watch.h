// Keeps an eye on the game's own heap (cMemMan, a fixed block), so that a leak shows up long before it is full.
//
//  - Every time the player leaves the front end for an event, the log says how much the front end needed at its least.
//    The same screens should need the same memory each time, so when it keeps growing the log warns.
//  - With --game-option=memory_check=true, every block is tracked with the calls that asked for it, and the same
//    moments list the places that hold more than last time (tools/ssx3/memory_report.py names them). It is slow.
//  - A heap that is full no longer ends the game: the block comes from the port's arena, and the log says so.
#pragma once

#include <stddef.h>

namespace port {

// The game's heap is up (system_init).
void memory_watch_start();
// Once an update.
void memory_watch_tick();
// A race starts loading, or is over.
void memory_watch_stage(bool race);

} // namespace port
