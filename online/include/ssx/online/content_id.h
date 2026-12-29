#pragma once

#include <string_view>

namespace ssx::online {

// The game a content id belongs to ("ssx3/course/ARA1" -> "ssx3"); empty if it isn't one.
inline std::string_view ContentGame(std::string_view id) {
  const size_t slash = id.find('/');
  return slash == std::string_view::npos ? std::string_view{} : id.substr(0, slash);
}

}  // namespace ssx::online
