#pragma once

#include <string>
#include <vector>

namespace ssx::platform {

// What a log should say of the machine it is from: the system, processor, memory, graphics cards with their drivers, and
// displays, a line each. Nothing that says whose it is.
std::vector<std::string> DescribeSystem();
// Whether this is the Windows version on another system, under Wine or Proton.
bool UnderWine();

// The memory of its own that a graphics card has, in bytes, by its name as the driver gives it. 0 where that isn't known.
unsigned long long GraphicsMemory(const std::string& card);
// The memory that this program has taken for itself, in bytes. 0 where that isn't known.
unsigned long long UsedMemory();

// From now on a crash is logged with its place in the program and what called it, before the system deals with it as usual.
// `begins` is called first, before any of that is logged, and returns what a box is to say above where it was; empty: no box.
void LogCrashes(std::string (*begins)());

// Tells the player something without our own renderer, for when there is none. Waits until it is closed.
void ShowErrorBox(const std::string& title, const std::string& text);
// Opens a web page in the system's browser. False if it can't.
bool OpenLink(const std::string& link);
// Puts text on the clipboard. On the thread that made the window. False if it can't.
bool CopyText(const std::string& text);
// Shows a folder (UTF-8, all of its path) in the system's file manager. False if it can't.
bool OpenFolder(const std::string& path);
// Whether there is a file manager to show one in; phones have none that takes a path.
bool CanOpenFolders();

}  // namespace ssx::platform
