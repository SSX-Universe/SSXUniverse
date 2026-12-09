#include "ssx/core/log.h"

#include <cstdio>
#include <mutex>

namespace ssx::log {
namespace {

std::mutex g_mutex;
Sink g_sink = nullptr;
Level g_minLevel = Level::Debug;

const char* LevelTag(Level level) {
  switch (level) {
    case Level::Debug: return "DEBUG";
    case Level::Info: return "INFO ";
    case Level::Warn: return "WARN ";
    case Level::Error: return "ERROR";
  }
  return "?????";
}

}  // namespace

void SetSink(Sink sink) {
  std::lock_guard lock(g_mutex);
  g_sink = sink;
}

void SetMinLevel(Level level) {
  std::lock_guard lock(g_mutex);
  g_minLevel = level;
}

void Write(Level level, std::string_view message) {
  std::lock_guard lock(g_mutex);
  if (level < g_minLevel) return;
  if (g_sink) {
    g_sink(level, message);
    return;
  }
  std::fprintf(stderr, "[%s] %.*s\n", LevelTag(level), static_cast<int>(message.size()), message.data());
  std::fflush(stderr);
}

}  // namespace ssx::log
