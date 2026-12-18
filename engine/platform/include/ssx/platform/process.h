#pragma once

#include <string>
#include <vector>

namespace ssx::platform {

// The running executable (UTF-8), or empty.
std::string GetExecutablePath();

// Starts a program with these arguments (UTF-8; argument 0 is not included) and does not wait for it.
bool StartProcess(const std::string& executable, const std::vector<std::string>& args);

// Ends the process at once: no destructors, no waiting for other threads. For leaving a game module that cannot
// be unloaded (docs/adr/0005-decomp-integration.md); save anything that matters first.
[[noreturn]] void TerminateProcessNow(int code);

}  // namespace ssx::platform
