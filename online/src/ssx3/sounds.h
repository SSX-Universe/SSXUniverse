#pragma once

// What a race in SSX 3 sounds like, from the player's install: the board on whatever is under it, wind, crashes, boost,
// what points and ubers sound like, the rider's grunts and the songs. What is played when, and how loud, is the game's own
// code (game/sound); this reads its recordings, tells it of the ride and plays what it asks for.
#include "ssx/audio/stage.h"
#include "ssx/online/sounds.h"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::online::ssx3 {

class SceneThings;

// The look option for the radio's DJ.
inline constexpr std::string_view kDjSpeech = "dj_speech";

// A thing on the course with sounds of its own: places around it that sound, sounds for being hit, or both.
struct SoundingThing {
  u32 id = 0;     // its resource id
  size_t at = 0;  // of its record (tInstanceAudioData) in the file
};
// Those of a section's sound file whose records are as the game's code trusts them: whole, of known kinds, with triggers
// there are settings for, and no more than the game's four places to a thing (more are cut off in the file). `stands` says
// where each thing of the course is; one that isn't there makes no sound.
std::vector<SoundingThing> CheckSoundingThings(std::vector<u8>& file, const std::unordered_map<u32, std::array<float, 3>>& stands, i32 triggers);

// The sounds of one of the game's banks (BNKl), by their numbers there; null for one that is missing or can't be read.
std::vector<std::shared_ptr<const audio::Patch>> ReadSoundBank(std::span<const u8> bank);

// Only what the course itself sounds like, for a race by another game's rules: its places, its things (whose noises come from
// course_life.cpp) and its crowds.
std::unique_ptr<online::CourseSounds> MakeCourseSounds(const std::string& filesDir, const SceneThings& things, std::string* error);

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, const online::CourseDetails* details,
                                              std::string* error);

}  // namespace ssx::online::ssx3
