#include "course_sounds.h"

#include "../common/bank_library.h"
#include "sound/bxaudio.h"
#include "sound/fileparser.h"
#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace ssx::online::ssx1 {
namespace {

using audio::Stage;
using Library = common::BankLibrary<game::cSoundLibrary>;

class Sounds final : public CourseSounds {
public:
  explicit Sounds(std::shared_ptr<CourseFiles> files) : files_(std::move(files)), audio_(&library_) {}

  bool Load(std::string* error) {
    const auto text = [&](const char* file, std::string& out) {
      std::vector<u8> bytes;
      if (!platform::ReadFile(platform::JoinPath(files_->filesDir, file), bytes) || bytes.size() > size_t{1} << 20) return false;
      out.assign(bytes.begin(), bytes.end());
      return true;
    };
    std::string banks;
    if (!library_.archive.Open(platform::JoinPath(files_->filesDir, "DATA/AUDIO/AUDIO.BIG"), error)) return false;
    if (!text("DATA/CONFIG/BANKS.INF", banks)) {
      if (error) *error = "DATA/CONFIG/BANKS.INF can't be read";
      return false;
    }
    LoadBanks(banks, files_->name);
    game::tSoundBoxGrid& boxes = audio_.SoundBoxes;
    const game::tWorldHeader& course = *files_->data.Header;
    if (!boxes.initBoxGrid(files_->soundBoxes.data(), files_->soundBoxes.size())) {
      log::Warn("SSX (2000): {}'s surroundings can't be read", files_->code);
      boxes = {};
    }
    boxes.OriginX = course.OriginX, boxes.OriginY = course.OriginY, boxes.CellSize = static_cast<float>(course.GroupSize);
    for (const std::string& bank : audio_.BankNames) library_.Read(bank);  // now, not as somebody comes near
    return true;
  }

  void Begin(Stage& stage) override {
    library_.Reach(stage);
    const game::cBXAudio::tEnter enter(audio_);
    audio_.reset();
  }

  void Step(std::span<const LifeNoise> noises, std::span<const CameraView> ears, Stage& stage) override {
    library_.Reach(stage);
    const auto lost = [](const CameraView& ear) { return !std::isfinite(ear.position.x + ear.position.y + ear.position.z + ear.yaw + ear.pitch); };
    if (paused_ || ears.empty() || std::any_of(ears.begin(), ears.end(), lost)) return;
    const game::cBXAudio::tEnter enter(audio_);
    for (const LifeNoise& n : noises) {
      if (n.thing < 0 || static_cast<size_t>(n.thing) >= files_->things.size()) continue;
      game::tInstanceRecord* inst = files_->things[static_cast<size_t>(n.thing)];
      if (n.sound >= 0) audio_.WorldSound(inst, n.sound);
      else audio_.CollisionSound({n.place.x * 100.0f, n.place.y * 100.0f, n.place.z * 100.0f, 1.0f}, n.speed * 100.0f, inst);
    }
    const auto three = [](Vec3 v, float times = 1.0f) { return game::t3Vector(v.x * times, v.y * times, v.z * times); };
    std::vector<game::tEar> from;
    for (const CameraView& ear : ears) {
      const Vec3 ahead = ear.Forward(), right = ear.Right();
      from.push_back({three(ear.position, 100.0f), three(right), three(ahead), three(Cross(right, ahead))});
    }
    audio_.update(from);
  }

  void Pause(bool paused, Stage& stage) override {
    library_.Reach(stage);
    if (paused == paused_) return;
    paused_ = paused;
    const game::cBXAudio::tEnter enter(audio_);
    if (paused) audio_.reset();  // what sounds all the time starts again with the next step
  }

private:
  // The part of InGameInit that is for the course's banks.
  void LoadBanks(const std::string& text, const std::string& track) {
    game::FileParser banks(text.c_str(), static_cast<int>(text.size()));
    char base[0x80] = "", name[0x60];
    int level = 100;
    if (banks.FindSection("LEVELSCALING")) {
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignInt("SFXLEVEL", &level);
      }
    }
    if (level >= 0 && level <= 100) audio_.SfxVolumeScale = static_cast<float>(level) / 100.0f;
    banks.rewind();
    if (banks.FindSection("GLOBAL")) {
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignString("BASEPATH", base, sizeof(base));
      }
    }
    banks.rewind();
    while (const char* found = banks.FindNextSection()) {
      std::string section = found;
      std::transform(section.begin(), section.end(), section.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
      if (section.empty() || track.find(section) == std::string::npos) continue;
      while (!banks.IsEOF()) {
        banks.GetName();
        const auto file = [&] { return std::string(base) + name; };
        if (banks.AssignString("BANK", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_TRACK, file().c_str());
        else if (banks.AssignString("CROWD", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_CROWD, file().c_str());
        else if (banks.AssignString("SWAP", name, sizeof(name))) audio_.BankNames.push_back(file());
      }
    }
  }

  std::shared_ptr<CourseFiles> files_;
  Library library_{"SSX (2000)"};
  game::cBXAudio audio_;
  bool paused_ = false;
};

}  // namespace

std::unique_ptr<CourseSounds> LoadCourseSounds(std::shared_ptr<CourseFiles> files, std::string* error) {
  auto sounds = std::make_unique<Sounds>(std::move(files));
  if (!sounds->Load(error)) return nullptr;
  return sounds;
}

std::shared_ptr<const audio::Patch> HelicopterSound(const std::string& filesDir) {
  Library library{"SSX (2000)"};
  std::string why;
  if (!library.archive.Open(platform::JoinPath(filesDir, "DATA/AUDIO/AUDIO.BIG"), &why)) {
    log::Warn("SSX (2000): the helicopter can't be heard: {}", why);
    return nullptr;
  }
  const Library::Patches* sounds = library.Read("|data\\audio\\helicopt.bnk");  // the only one in there
  return sounds && !sounds->empty() ? sounds->front() : nullptr;
}

}  // namespace ssx::online::ssx1
