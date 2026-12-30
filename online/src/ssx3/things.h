#pragma once

// What an SSX 3 course keeps for SSX 3's own style alone (Course::details): where its world is, which the style has the
// game's own code load (course_world.h), and what of it the online engine's readers made for the parts of the game that
// aren't copied yet (the camera's zones, the places that sound).
//
// Ported from the SSX 3 decomp: camera/trigger/cameratriggerlist.cpp (the camera's zones).
#include "bytes.h"
#include "scripts.h"
#include "ssx/online/course.h"

#include "common.h"
#include "camera/trigger/cameratriggerman.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace ssx::online::ssx3 {

// The game's effect pictures, which scripts name by number.
inline constexpr size_t kEffects = 43;
inline constexpr i32 kFirstHaloEffect = 37;

// What a script's particle call describes (tParticleData), from something at `stands`. `picture` gives an effect's, or -1.
// It has no textures if none of them is known.
online::CourseEmitter EmitterFrom(const ScriptCall& call, const online::Placement& stands, const std::function<i32(i32)>& picture);

// How long an event lasts on one of the game's courses, from the player's program (style.cpp).
std::optional<double> EventSeconds(const std::string& filesDir, std::string_view courseId, online::EventKind kind);

class SceneThings final : public online::CourseDetails {
public:
  const char* GameId() const override { return "ssx3"; }

  // For a race by another game's rules (course_life.cpp).
  std::unique_ptr<online::CourseLife> NewLife(online::Ground& ground, const online::LifeRace& race) const override;
  std::unique_ptr<online::CourseSounds> LoadSounds(std::string* error) const override;
  bool GateSounds() const override { return true; }
  std::optional<double> TimeLimit(std::string_view courseId, online::EventKind kind) const override { return EventSeconds(filesDir_, courseId, kind); }

  // The install's files, their DATA/WORLDS/BAM.BIG, and the location (eBELocationID) a race on it starts in.
  void SetWorld(std::string filesDir, std::string bigPath, int location) { filesDir_ = std::move(filesDir), bigPath_ = std::move(bigPath), location_ = location; }
  const std::string& WorldPath() const { return bigPath_; }
  // All of that world's stream, for a race that goes through much of it; null when it is to be read from the file.
  void HoldWorld(std::shared_ptr<const std::vector<u8>> stream) { worldStream_ = std::move(stream); }
  const std::shared_ptr<const std::vector<u8>>& WorldStreamHeld() const { return worldStream_; }
  int Location() const { return location_; }

  // Of a course that is the whole mountain: the locations it is made of, for its map (course_map.h) and for whoever goes from
  // one to another. None for any other course.
  struct Session {
    bool there = false;
    Vec3 at, direction;  // m
  };
  struct MountainPart {
    int location = -1;                    // eBELocationID
    std::vector<Session> sessions;        // where its practice sessions begin, from the top; by the game's number for them
    std::vector<std::vector<Vec3>> ways;  // down it, and on to the next ones
  };
  void SetMountain(std::vector<MountainPart> parts) { mountain_ = std::move(parts); }
  const std::vector<MountainPart>& Mountain() const { return mountain_; }
  // The location somebody at `at` is on, going by whose way they are nearest to; or the start's.
  int PartAt(Vec3 at) const;
  // The location that has a session point at `place`, to a metre; below 0 if none does.
  int LocationAt(Vec3 place) const;
  // The nearest of the places that riders are put at: the session points, and where the race begins.
  struct Goal {
    int location = -1;  // below 0 for the race's own
    float away = 0.0f;  // m
  };
  std::optional<Goal> GoalNear(Vec3 at, Vec3 start) const;
  std::unique_ptr<online::CourseMap> LoadMap(std::string* error) const override;

  // Where the camera is another for a while. Those for replays are left out.
  void AddCameraZones(const std::vector<u8>& file);
  const std::vector<game::tCameraTrigger>& CameraZones() const { return zones_; }
  // The places on the course that sound: each section's file of them, and where the things they belong to stand (cm).
  void AddSounds(const std::vector<u8>& file) { soundFiles_.push_back(file); }
  void SetStands(u32 id, std::array<float, 3> at) { stands_[id] = at; }
  const std::vector<std::vector<u8>>& SoundFiles() const { return soundFiles_; }
  const std::unordered_map<u32, std::array<float, 3>>& Stands() const { return stands_; }
  // The sections' own banks of sounds, by their resource id, which the game attaches as the sections come (banks 8 and 9).
  void AddBank(u32 id, const std::vector<u8>& bank) { banks_[id] = bank; }
  const std::unordered_map<u32, std::vector<u8>>& Banks() const { return banks_; }

private:
  std::string filesDir_, bigPath_;
  std::shared_ptr<const std::vector<u8>> worldStream_;
  int location_ = -1;
  std::vector<MountainPart> mountain_;
  std::vector<std::vector<u8>> soundFiles_;
  std::unordered_map<u32, std::array<float, 3>> stands_;
  std::unordered_map<u32, std::vector<u8>> banks_;
  std::vector<game::tCameraTrigger> zones_;
};

}  // namespace ssx::online::ssx3
