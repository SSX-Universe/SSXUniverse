// The Cheats page of the launcher's in-game menu for SSX 3 (host_api.h's SsxCheat): test tools the owner asked for
// so debugging needs no command-line switches. The host sets them while the game is paused; the game thread takes
// them up after its next update (port_cheats_after_update, called from cGame::update).
#pragma once

#include <stdint.h>

struct SsxCheat;

namespace port {
namespace cheats {

const SsxCheat* list(uint32_t* count);
int32_t get(const char* key);
void set(const char* key, int32_t value);

} // namespace cheats

// A port debug switch (SSX3AR_NO_GLOW, ...): starts from the environment, can be changed at run time (the Cheats
// page). The reference stays valid for the process.
bool& debug_switch(const char* name);

} // namespace port
