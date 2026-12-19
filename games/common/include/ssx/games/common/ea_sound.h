#pragma once

// Reader for EA's sound formats as the SSX titles' PS2 releases use them: the music's streams (.mus: "SCHl", "SCCl",
// "SCDl" and "SCEl" blocks of EA-XA audio) and banks of short sounds (.bnk: "BNKl", PS-ADPCM audio).
//
// Both describe a sound by the tags of a "PT" header, which follow the SSX 3 decomp's sound library
// (snd/cmn/sgettag.cpp and stpparse.cpp). The EA-XA blocks were worked out from the SSX 3 NTSC-U disc and checked
// against what the game plays.
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::games::common {

struct EaSound {
  int rate = 0;                            // as played: with the sound's own change of pitch
  float volume = 1.0f;                     // 0..1, the sound's own
  std::vector<std::vector<i16>> channels;  // all of one length
};

// Adds the next piece of a stream, from its "SCHl" block at `at` to its "SCEl" block, to the end of `out` (empty, or a
// piece with as many channels). Moves `at` to the piece after it. False, with `out` as it was, for data that isn't one.
bool ReadEaStream(std::span<const u8> data, size_t& at, EaSound& out, std::string* error = nullptr);

// One sound of a bank.
bool ReadEaBankSound(std::span<const u8> bank, u32 index, EaSound& out, std::string* error = nullptr);

}  // namespace ssx::games::common
