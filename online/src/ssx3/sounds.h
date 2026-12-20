#pragma once

// What a race in SSX 3 sounds like, from the player's install: the board on whatever is under it, wind, crashes, boost,
// what points and ubers sound like, the rider's grunts and the songs. Ported from the decomp's sound/ssxSFX.cpp,
// ssxAudio.cpp, ssxSpeech.cpp and ssxMusic.cpp.
//
// The game also works out how high or low the board sounds, but sets every sound's pitch again by how the camera moves
// (cBankMonitorInstance::Update3D) before any of it is heard. So there is none of that here.
//
// Not here yet: crowds, sounds of the place and its machines, hitting things with a sound of their own, the announcer and
// what riders say, and loops in long jumps.
#include "ssx/online/course.h"
#include "ssx/online/sounds.h"

#include <array>
#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::ssx3 {

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, std::string* error);

// The curves its volumes follow (TABLE_Scale): straight from point to point.
struct Curve {
  std::array<float, 5> from, to;
  float At(float value) const;
};

// Which of the game's sets of sounds goes with what is under the board (cSSXAudio::Surface).
int SurfaceSounds(online::GroundKind kind);

}  // namespace ssx::online::ssx3
