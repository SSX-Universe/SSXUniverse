// The port's log lines (games/ssx3/port/core/log.h), through the engine's log.
#pragma once

#include <stdarg.h>
#include <stdio.h>

#include "ssx/core/log.h"

namespace ssx::online::ssx3::game::port {

// level: 0 info, 1 warning, 2 error.
inline void log(int level, const char* format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (level >= 2) {
        ssx::log::Error("SSX 3: {}", line);
    } else if (level == 1) {
        ssx::log::Warn("SSX 3: {}", line);
    } else {
        ssx::log::Debug("SSX 3: {}", line);
    }
}

} // namespace ssx::online::ssx3::game::port

#define PORT_LOGI(...) ::ssx::online::ssx3::game::port::log(0, __VA_ARGS__)
#define PORT_LOGW(...) ::ssx::online::ssx3::game::port::log(1, __VA_ARGS__)
#define PORT_LOGE(...) ::ssx::online::ssx3::game::port::log(2, __VA_ARGS__)

// The port's timing of pieces of work (games/ssx3/port/include/ps2/tick.h): not kept here.
#define PORT_PROFILE(name) ((void)0)
