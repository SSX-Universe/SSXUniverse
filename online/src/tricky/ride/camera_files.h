#pragma once

// The game's camera files (DATA/CAMERA/*.CML): what a course's views are, which the copies in camera/ trust. This file is ours.
#include "ssx/core/types.h"

#include <string>
#include <vector>

namespace ssx::online::tricky {

// What a course's own file is called, by its number among the game's courses (tVenue), without its folder and ending. Empty if
// it has none.
std::string CameraFileOf(int venue);

// Looks over a camera file and makes it safe for the game's code: whatever a record has left unset (the files are full of what
// was in the memory of the tool that wrote them) or that points at nobody is put right. False (with `error`) if it is no such file.
bool ReadyCameraFile(std::vector<u8>& file, std::string* error);

}  // namespace ssx::online::tricky
