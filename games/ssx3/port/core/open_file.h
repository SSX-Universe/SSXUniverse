// fopen for the port's own files, whose paths are UTF-8 as everywhere in the port. Windows' fopen takes the computer's
// own code page instead, so a folder with other letters in its name (often the user's) couldn't be opened.
#pragma once

#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <string>

namespace port {

inline FILE* open_file(const std::string& path, const char* mode)
{
#ifdef _WIN32
    return _wfopen(std::filesystem::u8path(path).c_str(), std::wstring(mode, mode + strlen(mode)).c_str());
#else
    return fopen(path.c_str(), mode);
#endif
}

} // namespace port
