// The rows SSX 3 puts on the launcher's in-game menu (host_api.h's SSX_CHEAT_MENU_ROW; listed in cheats.cpp).
#pragma once

#include <stdint.h>

namespace port {
namespace menu_rows {

// Both return false when `key` isn't one of them. The value: whether it can be used now.
bool get(const char* key, int32_t* value);
bool set(const char* key);

} // namespace menu_rows
} // namespace port
