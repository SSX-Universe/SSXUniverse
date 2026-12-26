#pragma once

#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace ssx::log {

// Detail is the play-by-play (a controller that shakes, every sound a course asks for): left out unless it is asked for
// with SetMinLevel, so that the log stays short enough to read.
enum class Level { Detail, Debug, Info, Warn, Error };

using Sink = void (*)(Level level, std::string_view message);

// Replaces the default sink (stderr). Pass nullptr to restore the default.
void SetSink(Sink sink);
// Gets every message as well, wherever it goes otherwise. Called by one thread at a time. Pass nullptr for none.
void SetCopy(Sink copy);
const char* LevelTag(Level level);  // five letters: "WARN "
void SetMinLevel(Level level);  // Debug to begin with
void Write(Level level, std::string_view message);
// An error, while the program is going down: never waits for a thread that was just logging.
void WriteFromCrash(std::string_view message);

template <class... Args>
void Detail(std::format_string<Args...> fmt, Args&&... args) {
  Write(Level::Detail, std::format(fmt, std::forward<Args>(args)...));
}
template <class... Args>
void Debug(std::format_string<Args...> fmt, Args&&... args) {
  Write(Level::Debug, std::format(fmt, std::forward<Args>(args)...));
}
template <class... Args>
void Info(std::format_string<Args...> fmt, Args&&... args) {
  Write(Level::Info, std::format(fmt, std::forward<Args>(args)...));
}
template <class... Args>
void Warn(std::format_string<Args...> fmt, Args&&... args) {
  Write(Level::Warn, std::format(fmt, std::forward<Args>(args)...));
}
template <class... Args>
void Error(std::format_string<Args...> fmt, Args&&... args) {
  Write(Level::Error, std::format(fmt, std::forward<Args>(args)...));
}

}  // namespace ssx::log
