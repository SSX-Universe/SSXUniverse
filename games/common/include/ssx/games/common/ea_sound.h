#pragma once

// Reader for EA's sound formats as the SSX titles' PS2 releases use them: the music's streams (.mus: "SCHl", "SCCl",
// "SCDl" and "SCEl" blocks of EA-XA or MicroTalk audio) and banks of short sounds (.bnk: "BNKl", PS-ADPCM audio).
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

// One of the sounds that make up a sound of a bank, with how it goes as it plays.
struct EaLayer {
  EaSound sound;
  bool loops = false;
  size_t loopFrom = 0, loopTo = 0;  // samples; the second is one past the last
  float pan = 0.0f;                 // -1 to 1: to the left or right
  float randomVolume = 0.0f;        // 0 to 1
  float randomCents = 0.0f;
  struct Point {
    float seconds = 0.0f, volume = 0.0f;  // less than 0 seconds to stay there
  };
  float startVolume = 1.0f;
  std::vector<Point> envelope;        // empty: none
  std::vector<float> tremolo, vibrato;  // the volume's factor, and cents, every hundredth of a second, over and over
  // Which notes and how hard they are played, for sounds played as an instrument (by MIDI): the layer plays only for
  // a key and velocity in these, 0 to 127 (`sound` is at key 60).
  int keyMin = 0, keyMax = 127, velocityMin = 0, velocityMax = 127;
  float bendCents = 0.0f;       // how far the pitch bend goes, either way
  float releaseSeconds = -1.0f; // how long it fades once its note is let go; less than 0 to stop at once
};
struct EaPatch {
  std::vector<EaLayer> layers;  // all play together
  float randomCents = 0.0f;
};

// All that one sound of a bank is made of.
bool ReadEaBankPatch(std::span<const u8> bank, u32 index, EaPatch& out, std::string* error = nullptr);
// Only the first of it, without what it does as it plays.
bool ReadEaBankSound(std::span<const u8> bank, u32 index, EaSound& out, std::string* error = nullptr);

}  // namespace ssx::games::common
