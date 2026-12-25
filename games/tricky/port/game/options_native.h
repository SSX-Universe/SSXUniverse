// The launcher's settings and its Cheats page for SSX Tricky (options_native.cpp), as SSX 3's port has them.
#pragma once

#include <stdint.h>

struct SsxCheat;

// Takes up what changed in the launcher's settings and on its Cheats page. On the game's thread, before each update.
void port_update_options();

namespace port {
namespace cheats {

// For the host, on its thread, while the game waits in present.
const SsxCheat* list(uint32_t* count);
int32_t get(const char* key);
void set(const char* key, int32_t value);

} // namespace cheats
} // namespace port
