#pragma once

#include "ssx/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::platform {

// Directory containing the running executable, with a trailing separator.
std::string GetBasePath();

// Per-user writable folder for settings and other launcher data, with a trailing
// separator. Created if missing. Empty string if the platform has none.
std::string GetUserDataPath();

// Joins two path fragments with a single '/'.
std::string JoinPath(std::string_view a, std::string_view b);

// Reads a whole file. Paths are UTF-8. Returns false (and leaves `out` empty) on failure.
bool ReadFile(const std::string& path, std::vector<u8>& out);

// Writes a whole file by writing a temporary file next to it and renaming it into
// place, so a crash never leaves a half-written file. Returns false on failure.
bool WriteFile(const std::string& path, std::string_view data);

}  // namespace ssx::platform
