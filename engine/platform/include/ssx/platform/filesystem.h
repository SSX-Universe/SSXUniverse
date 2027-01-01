#pragma once

#include "ssx/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::platform {

// Directory containing the running executable, with a trailing separator.
std::string GetBasePath();

// Portable mode: with a file named portable.ini (its contents don't matter) in `base`, the program's folder, everything
// is kept in "Data" beside it instead of the user's folders. Returns that folder, with a trailing separator, or an
// empty string when not portable. A "recompdata" there, from when RecompLauncher started the program, goes on being used
// instead, also without a portable.ini, unless portable mode has a Data already.
std::string PortableDataPath(const std::string& base);
// The running program's own, which GetUserDataPath and GetLocalDataPath follow. From an AppImage with a portable.ini in it,
// Data is beside the AppImage.
std::string PortableDataPath();

// Whether RecompLauncher started the program (docs/recomplauncher.md). It installs the new versions itself, and everything the
// program writes has to be in the folder it gives, RecompLauncherDataPath, with a trailing separator, which goes before portable
// mode. Started without it, that is a folder it left beside the program, as in PortableDataPath, or empty.
bool StartedByRecompLauncher();
std::string RecompLauncherDataPath();

// Per-user writable folder for settings and other launcher data, with a trailing
// separator. Created if missing. Empty string if the platform has none.
std::string GetUserDataPath();

// For what can be made again at any time, with a trailing separator: GetLocalDataPath, or "cache" in RecompLauncher's folder.
std::string GetCachePath();

// Joins two path fragments with a single '/'.
std::string JoinPath(std::string_view a, std::string_view b);

// Lets a file be started as a program. Does nothing on Windows, where every file can be.
bool MakeExecutable(const std::string& path);

// Reads a whole file. Paths are UTF-8. Returns false (and leaves `out` empty) on failure.
bool ReadFile(const std::string& path, std::vector<u8>& out);

// Writes a whole file by writing a temporary file next to it and renaming it into
// place, so a crash never leaves a half-written file. Returns false on failure.
bool WriteFile(const std::string& path, std::string_view data);

}  // namespace ssx::platform
