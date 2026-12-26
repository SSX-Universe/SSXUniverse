// The launcher's settings and its Cheats page for SSX (options_native.h): none yet.
#include "options_native.h"

const SsxCheat* port::cheats::list(uint32_t* count)
{
    *count = 0;
    return nullptr;
}

int32_t port::cheats::get(const char*)
{
    return 0;
}

void port::cheats::set(const char*, int32_t) {}
