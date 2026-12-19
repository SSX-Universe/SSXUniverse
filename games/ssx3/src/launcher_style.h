#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"
#include "ssx/install/importer.h"

#include <span>
#include <string>

namespace ssx::games::ssx3 {

// Reads a font of the game (DATA/FONTS/*.SFN): its letters as a sheet (white, coverage in alpha), and the lines that
// describe them in a launcher style ("glyph = ..."). False if the file can't be read.
bool ReadStyleFont(std::span<const u8> sfn, Image& sheet, std::string& glyphLines);

// Makes the launcher's SSX 3 style (ssx/launcher/style.h) from the player's disc: the menus' colours, mountain, frame
// and lettering. Cosmetic: problems are logged, never fatal to the install.
void ExtractStyle(install::ImportContext& ctx);

}  // namespace ssx::games::ssx3
