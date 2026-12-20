#pragma once

// Loads an SSX 3 rider from the player's install: what they wear, put on one skeleton, and the animations they move by.
#include "ssx/online/figure.h"

#include <string>
#include <string_view>

namespace ssx::online::ssx3 {

// By the rider's key, such as "zoe" (EventCharacter::artKey). False (with `error`) if there is none, or a file can't be read.
bool LoadRider(const std::string& filesDir, std::string_view key, online::Character& out, std::string* error);

}  // namespace ssx::online::ssx3
