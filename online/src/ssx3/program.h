#pragma once

// The game's program in the player's install (SLUS_207.72), which some of its tables are in. They are read from there, as
// they can't be handed out with SSX Online.
#include "bytes.h"

namespace ssx::online::ssx3 {

inline constexpr const char* kProgram = "SLUS_207.72";

// Where what is at `address` in the game's memory is in the file, which is an ELF; 0 if it isn't all in there.
size_t InProgram(const Bytes& program, u32 address, size_t size);

}  // namespace ssx::online::ssx3
