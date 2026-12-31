#pragma once

#include "ssx/core/types.h"

#include <optional>
#include <string>
#include <vector>

namespace ssx::platform {

// The running executable (UTF-8), or empty. From an AppImage it is that file, which is what can be started again and
// replaced; what is in it is at GetBasePath, and read-only.
std::string GetExecutablePath();

// The AppImage the program runs from (Linux), or empty.
std::string GetAppImagePath();

// Starts a program with these arguments (UTF-8; argument 0 is not included) and does not wait for it.
bool StartProcess(const std::string& executable, const std::vector<std::string>& args);

// The same, but waits for its end and gives what it returned; nothing if it doesn't start or takes longer, when it is stopped.
// Windows and Linux.
std::optional<int> RunProcess(const std::string& executable, const std::vector<std::string>& args, double seconds);

// How many processes run this very file, this one included. 0 where the system doesn't say.
int CountProcesses(const std::string& executable);

// The system's number of this process.
u32 ProcessId();

// Ends the process at once: no destructors, no waiting for other threads. For leaving a game module that cannot
// be unloaded (docs/adr/0005-decomp-integration.md); save anything that matters first.
[[noreturn]] void TerminateProcessNow(int code);

// What the program was started with, without its own name, as UTF-8. On Windows main's argv has lost every letter that
// the computer's own code page doesn't know.
std::vector<std::string> CommandLineArguments(int argc, char** argv);

// The program is one without a console, so that none opens with it. This writes what it prints to the console it was started
// from, or, with `open`, to one of its own if there is none. Output that goes to a file or another program stays there.
void UseConsole(bool open);

// For a program without a window: whether it was asked to end, by Ctrl+C or by closing its console, since WatchForStop. Then it
// has about 3 seconds to do so.
void WatchForStop();
bool StopAsked();
// For a program that asks for one line after another: a console window of its own on Windows, as the one it was started from goes on
// with its own prompt. Nothing if its input comes from a file or another program.
void OpenConsoleToAsk();
// The next line of the input, UTF-8 and without its end; it waits for it. Nothing once there are no more.
bool ReadConsoleLine(std::string& line);

}  // namespace ssx::platform
