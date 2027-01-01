#pragma once

#include "ssx/core/types.h"

#include <optional>
#include <string>

namespace ssx::platform { class FileReader; }

namespace ssx::install {

// The consoles whose discs hold something for a game that is played from its PS2 disc (GameImporter::Extras). Theirs have
// no ISO 9660 filesystem of use, so IdentifyResult doesn't know them.
enum class Console { Xbox, GameCube };

const char* ConsoleName(Console console);  // "Xbox"

// What such a disc says about itself.
struct ConsoleDisc {
  Console console = Console::Xbox;
  std::string id;     // Xbox: the title id as on the box, "EA-001"; GameCube: the game and maker codes and the version, "GXXE69 v0"
  std::string title;  // what it is called in there; what isn't ASCII is a '?'
};

// Nothing for anything else, and for a damaged one. Reads only what names the disc.
std::optional<ConsoleDisc> ReadConsoleDisc(platform::FileReader& image);
std::optional<ConsoleDisc> ReadConsoleDisc(const std::string& path);

}  // namespace ssx::install
