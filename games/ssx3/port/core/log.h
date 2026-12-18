// The port's log lines, through the host's log (host/module.cpp). From SSX3AR's port/core/log.h.
#pragma once

namespace port {
// level: 0 info, 1 warning, 2 error (SsxLogLevel).
void log(int level, const char* format, ...)
#if defined(__clang__) || defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
} // namespace port

#define PORT_LOGI(...) ::port::log(0, __VA_ARGS__)
#define PORT_LOGW(...) ::port::log(1, __VA_ARGS__)
#define PORT_LOGE(...) ::port::log(2, __VA_ARGS__)
