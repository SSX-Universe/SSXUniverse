#include "ssx/core/log.h"

#include <cstdio>
#include <mutex>

namespace ssx::log {
namespace {

std::recursive_mutex g_mutex;  // a crash can come from inside a sink
Sink g_sink = nullptr, g_copy = nullptr;
Level g_minLevel = Level::Debug;

}  // namespace

const char* LevelTag(Level level) {
  switch (level) {
    case Level::Detail: return "MORE ";
    case Level::Debug: return "DEBUG";
    case Level::Info: return "INFO ";
    case Level::Warn: return "WARN ";
    case Level::Error: return "ERROR";
  }
  return "?????";
}

void SetSink(Sink sink) {
  std::lock_guard lock(g_mutex);
  g_sink = sink;
}

void SetCopy(Sink copy) {
  std::lock_guard lock(g_mutex);
  g_copy = copy;
}

void SetMinLevel(Level level) {
  std::lock_guard lock(g_mutex);
  g_minLevel = level;
}

namespace {

void Give(Level level, std::string_view message) {
  if (level < g_minLevel) return;
  if (g_copy) g_copy(level, message);
  if (g_sink) {
    g_sink(level, message);
    return;
  }
  std::fprintf(stderr, "[%s] %.*s\n", LevelTag(level), static_cast<int>(message.size()), message.data());
  std::fflush(stderr);
}

}  // namespace

void Write(Level level, std::string_view message) {
  std::lock_guard lock(g_mutex);
  Give(level, message);
}

void WriteFromCrash(std::string_view message) {
  const std::unique_lock lock(g_mutex, std::try_to_lock);
  Give(Level::Error, message);
}

}  // namespace ssx::log
