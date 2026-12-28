#include "course_sounds.h"

#include "../common/bank_library.h"
#include "sound/bxaudio.h"
#include "sound/fileparser.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace ssx::online::tricky {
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
    std::string banks, chants, levels;
    if (!library_.archive.Open(platform::JoinPath(files_->filesDir, "DATA/AUDIO/AUDIO.BIG"), error)) return false;
    if (!text("DATA/CONFIG/BANKS.INF", banks)) {
      if (error) *error = "DATA/CONFIG/BANKS.INF can't be read";
      return false;
    }
    std::string track = files_->code;
    std::transform(track.begin(), track.end(), track.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    if (track == "MERQUER") audio_.EverywhereSound = 0x7A;  // cBXAudio::WorldSound's kVenueMerquryCity
    LoadBanks(banks, track);
    // cBXAudio::LoadAmbienceNames
    if (text("DATA/CONFIG/CHANT.INF", chants)) {
      const int size = static_cast<int>(chants.size());
      game::FileParser file(chants.c_str(), size);
      char name[0x40];
      if (file.FindSection("GLOBAL")) {
        while (!file.IsEOF()) {
          if (file.AssignString(file.GetName(), name, sizeof(name))) audio_.BankNames.emplace_back(name);
        }
      }
      audio_.Triggers.LoadChantBanks(chants.c_str(), size);
    }
    if (text("DATA/CONFIG/AUDIO.INF", levels)) {
      game::FileParser file(levels.c_str(), static_cast<int>(levels.size()));
      int level = 100;
      if (file.FindSection("IGLEVELSCALING")) {
        while (!file.IsEOF()) {
          file.GetName();
          file.AssignInt("SFXLEVEL", &level);
        }
      }
      audio_.SfxVolume = static_cast<float>(std::clamp(level, 0, 200)) / 100.0f;
    }
    // What the course's places ask for is read now, not as somebody comes near.
    if (const game::cWorldSound* world = files_->course.Sounds()) {
      for (const auto& box : world->Boxes) {
        for (const int trigger : TriggersOf(*box.Audio)) {
          for (const bool first : {true, false}) {
            if (const char* bank = game::cWorldTriggerManager::SwapBankPath(trigger, first)) library_.Read(bank);
          }
          if (trigger != game::AUDIO_TRIGGER_CHANT) continue;
          for (const auto& name : audio_.Triggers.ChantBank[game::GENERAL_CHANTS]) {
            if (name[0]) library_.Read(name);
          }
        }
      }
    }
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
      const game::tResolveFile& file = files_->course.File();
      if (n.thing < 0 || n.thing >= file.NumInstances) continue;
      game::tInstanceRecord* inst = file.Instances.get() + n.thing;
      if (n.sound >= 0) audio_.WorldSound(inst, n.sound);
      else audio_.CollisionSound({n.place.x * 100.0f, n.place.y * 100.0f, n.place.z * 100.0f, 1.0f}, n.speed * 100.0f, inst);
    }
    const auto three = [](Vec3 v, float times = 1.0f) { return game::t3Vector(v.x * times, v.y * times, v.z * times); };
    std::vector<game::tEar> from;
    for (const CameraView& ear : ears) {
      const Vec3 ahead = ear.Forward(), right = ear.Right();
      from.push_back({three(ear.position, 100.0f), three(right), three(ahead), three(Cross(right, ahead))});
    }
    audio_.update(files_->course.Sounds(), from);
  }

  void Pause(bool paused, Stage& stage) override {
    library_.Reach(stage);
    if (paused == paused_) return;
    paused_ = paused;
    const game::cBXAudio::tEnter enter(audio_);
    if (paused) audio_.reset();  // what sounds all the time starts again with the next step
  }

private:
  // The part of InGameLoad that is for the course's banks.
  void LoadBanks(const std::string& text, const std::string& track) {
    game::FileParser banks(text.c_str(), static_cast<int>(text.size()));
    char path[0x80] = "", base[0x80], name[0x60];
    if (banks.FindSection("GLOBAL")) {
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignString("BASEPATH", path, sizeof(path));
      }
    }
    banks.rewind();
    while (const char* section = banks.FindNextSection()) {
      if (std::string_view(section).find(track) == std::string_view::npos) continue;
      std::copy(std::begin(path), std::end(path), base);
      while (!banks.IsEOF()) {
        banks.GetName();
        banks.AssignString("BASEPATH", base, sizeof(base));
        const auto file = [&] { return std::string(base) + name; };
        if (banks.AssignString("BANK", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_TRACK, file().c_str());
        else if (banks.AssignString("CROWD", name, sizeof(name))) library_.BANK_load(game::SOUND_BANK_CROWD, file().c_str());
        else if (banks.AssignString("SWAP", name, sizeof(name))) audio_.BankNames.push_back(file());
      }
    }
  }

  static std::vector<int> TriggersOf(const game::tInstanceAudio& audio) {
    std::vector<int> triggers;
    const char* cursor = audio.Data->Volumes;
    for (int i = 0; i < audio.Data->NumVolumes; ++i) {
      const auto* volume = reinterpret_cast<const game::tAudioVolume*>(cursor);
      triggers.push_back(volume->m_eTrigger);
      Skip(cursor, volume->m_eType);
    }
    return triggers;
  }
  static void Skip(const char*& cursor, int type) {
    using namespace game;
    SKIP_AUDIO_VOLUME(cursor, type)
  }

  std::shared_ptr<CourseFiles> files_;
  Library library_{"SSX Tricky"};
  game::cBXAudio audio_;
  bool paused_ = false;
};

}  // namespace

std::unique_ptr<CourseSounds> LoadCourseSounds(std::shared_ptr<CourseFiles> files, std::string* error) {
  auto sounds = std::make_unique<Sounds>(std::move(files));
  if (!sounds->Load(error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::tricky
