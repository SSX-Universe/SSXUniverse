#pragma once

// Sounds for the launcher styles the SSX titles' importers make (docs/launcher-styles.md), from the archives on the disc.
#include "ssx/core/types.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/vfs/iso9660.h"

#include <string>
#include <vector>

namespace ssx::games::common {

// Part of a file in one of the disc's BIG archives, without reading the rest (the music's are hundreds of megabytes). No
// more than there is of it. False if the archive or the file isn't there or can't be read.
bool ReadArchived(vfs::IsoImage& image, const char* archive, const char* name, u64 offset, size_t size, std::vector<u8>& bytes);

// The sound as a WAV file. False if it has no channels or more than two, or can't be written.
bool WriteWav(const std::string& path, const EaSound& sound);

}  // namespace ssx::games::common
