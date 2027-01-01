#include "sounds.h"

#include "at_once.h"
#include "show.h"
#include "song.h"
#include "stage.h"
#include "things.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/online/course_life.h"
#include "ssx/online/content.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "ai/ridermetrix.h"
#include "sound/ssxaudio.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>

namespace ssx::online::ssx3 {
namespace {

using audio::Stage;

// The game's letters are a byte each (Windows-1252, of which its songs use what Latin-1 has too).
std::string Utf8(const std::string& text) {
  std::string out;
  for (const char c : text) {
    const u8 b = static_cast<u8>(c);
    if (b < 0x80) out += c;
    else out += static_cast<char>(0xC0 | b >> 6), out += static_cast<char>(0x80 | (b & 0x3F));
  }
  return out;
}

// --- The recordings ---

// The banks that are in memory during a race (data/config/banks.inf, [WORLD]), by the numbers the game loads them as.
struct Bank {
  int number;
  const char* file;  // in DATA/AUDIO/AUDIO.BIG
};
// The WORLD section of data/config/banks.inf (cSSXAudio::InGameLoad): the slots and what is in them.
constexpr Bank kBanks[] = {{0, "data/audio/zbxsfx.bnk"}, {1, "data/audio/zboard.bnk"}, {16, "data/audio/zboardSPU.bnk"}, {10, "data/audio/land.bnk"},
                           {2, "data/audio/Mtn.bnk"}, {5, "data/audio/Crowd.bnk"}, {4, "data/audio/Transport.bnk"}};
constexpr int kCrowdBank = 5;
constexpr int kGruntBank = 14, kOthersGruntBank = 15;

// The rider's grunts, and the number the game knows them by (cRider::getIdentity).
struct Grunts {
  const char* rider;
  const char* file;
  int identity;
};
constexpr Grunts kGrunts[] = {{"moby", "GRNT_MOB.BNK", 0}, {"kaori", "GRNT_KAO.BNK", 1}, {"allegra", "GRNT_ARI.BNK", 2}, {"mac", "GRNT_MAC.BNK", 3}, {"zoe", "GRNT_ZOE.BNK", 4},
                              {"griff", "GRNT_GRF.BNK", 5}, {"elise", "GRNT_ELI.BNK", 6}, {"nate", "GRNT_NAT.BNK", 7}, {"psymon", "GRNT_PSY.BNK", 8}, {"viggo", "GRNT_VIG.BNK", 9}};

// A sound of a bank, and for each of its layers what the library plays it for when it is played as a note (by MIDI).
struct BankSound {
  std::shared_ptr<const audio::Patch> patch;
  struct Keys {
    int keyMin = 0, keyMax = 127, velocityMin = 0, velocityMax = 127;
    float bendCents = 0.0f, releaseSeconds = -1.0f;
  };
  std::vector<Keys> keys;
  bool AllKeys() const {
    for (const Keys& k : keys) {
      if (k.keyMin > 0 || k.keyMax < 127 || k.velocityMin > 0 || k.velocityMax < 127) return false;
    }
    return true;
  }
};
using Patches = std::vector<BankSound>;
std::shared_ptr<const audio::Patch> ToPatch(games::common::EaPatch&& in);

Patches ReadBank(std::span<const u8> bytes) {
  const u32 count = bytes.size() >= 8 ? u32{bytes[6]} | u32{bytes[7]} << 8 : 0;
  Patches sounds(count);
  for (u32 i = 0; i < count; ++i) {
    games::common::EaPatch patch;
    std::string error;
    if (!games::common::ReadEaBankPatch(bytes, i, patch, &error)) {
      if (error != "no such sound") log::Debug("SSX 3: sound {} of a bank of {} can't be read: {}", i, count, error);
      continue;
    }
    for (const games::common::EaLayer& l : patch.layers) {
      sounds[i].keys.push_back({l.keyMin, l.keyMax, l.velocityMin, l.velocityMax, l.bendCents, l.releaseSeconds});
    }
    sounds[i].patch = ToPatch(std::move(patch));
  }
  return sounds;
}

std::shared_ptr<const audio::Patch> ToPatch(games::common::EaPatch&& in) {
  auto patch = std::make_shared<audio::Patch>();
  patch->randomCents = in.randomCents;
  for (games::common::EaLayer& l : in.layers) {
    auto wave = std::make_shared<audio::Wave>();
    wave->rate = l.sound.rate;
    wave->channels = std::move(l.sound.channels);
    wave->loops = l.loops, wave->loopFrom = l.loopFrom, wave->loopTo = l.loopTo;
    audio::Layer layer;
    layer.wave = std::move(wave);
    layer.volume = l.sound.volume;
    layer.azimuth = std::sin(l.pan * 1.5707963f) * 1.5707963f;  // the library's table (SNDI_pantoazimuth)
    layer.randomVolume = l.randomVolume, layer.randomCents = l.randomCents;
    layer.startVolume = l.startVolume;
    for (const auto& p : l.envelope) layer.envelope.push_back({p.seconds, p.volume});
    layer.tremolo = std::move(l.tremolo), layer.vibrato = std::move(l.vibrato);
    patch->layers.push_back(std::move(layer));
  }
  return patch;
}

// --- What is read during a race ---

// A sound a speech file has at an offset, read once.
struct Saying {
  std::atomic<int> ready = 0;  // below 0 if it can't be read; the rest is there once it isn't 0
  std::shared_ptr<const audio::Patch> patch;
  float seconds = 0.0f;
};

// A bank of the course's sounds, which are read as riders come by.
struct SwapBank {
  std::atomic<int> ready = 0;  // as a saying's
  Patches sounds;
};

constexpr const char* kSounds = "DATA/AUDIO/AUDIO.BIG";
constexpr const char* kSpeechArchives[] = {kSounds, "DATA/AUDIO/SPEECH.BIG", "DATA/AUDIO/ENGLISH.BIG"};

// Reads on a thread of its own, as a slow disk takes longer over a sound than a picture may.
class Reader {
public:
  ~Reader() {
    {
      std::lock_guard<std::mutex> guard(lock_);
      ends_ = true;
    }
    more_.notify_all();
    if (worker_.joinable()) worker_.join();
  }
  // `archive` is one of kSpeechArchives, `path` a file in it.
  std::shared_ptr<Saying> ReadSaying(std::string filesDir, std::string archive, std::string path, u32 offset) {
    auto saying = std::make_shared<Saying>();
    Later({saying, nullptr, std::move(filesDir), std::move(archive), std::move(path), offset});
    return saying;
  }
  std::shared_ptr<SwapBank> ReadSwapBank(std::string filesDir, std::string path) {
    auto bank = std::make_shared<SwapBank>();
    Later({nullptr, bank, std::move(filesDir), kSounds, std::move(path)});
    return bank;
  }
  // For a recording, which has to have it in its place.
  void Wait(const std::atomic<int>& ready) {
    std::unique_lock<std::mutex> guard(lock_);
    done_.wait_for(guard, std::chrono::seconds(2), [&] { return ready != 0; });
  }

private:
  struct Task {
    std::shared_ptr<Saying> saying;
    std::shared_ptr<SwapBank> bank;  // or this
    std::string filesDir, archive, path;
    u32 offset = 0;
  };
  void Later(Task task) {
    {
      std::lock_guard<std::mutex> guard(lock_);
      work_.push_back(std::move(task));
    }
    if (!worker_.joinable()) worker_ = std::thread([this] { Work(); });
    more_.notify_one();
  }
  void Work() {
    while (true) {
      Task next;
      {
        std::unique_lock<std::mutex> guard(lock_);
        more_.wait(guard, [&] { return ends_ || !work_.empty(); });
        if (ends_) return;
        next = std::move(work_.front());
        work_.pop_front();
      }
      const bool good = Read(next);
      if (!good) log::Warn("SSX 3: the sounds in {} can't be read", next.path);
      {
        std::lock_guard<std::mutex> guard(lock_);
        (next.saying ? next.saying->ready : next.bank->ready) = good ? 1 : -1;
      }
      done_.notify_all();
    }
  }
  bool Read(const Task& task) {
    constexpr u32 kMost = 4u << 20;  // far more than anything said takes
    const auto [in, added] = archives_.try_emplace(task.archive);
    if (added) (void)in->second.Open(platform::JoinPath(task.filesDir, task.archive));
    const games::common::EaArchive::File* found = in->second.Find(task.path);
    if (!found || task.offset >= found->size) return false;
    if (task.bank) {
      constexpr u32 kSlot = 0x19000;  // what the game has room for
      std::vector<u8> bytes;
      if (found->size > kSlot || !in->second.Read(*found, bytes)) return false;
      task.bank->sounds = ReadBank(bytes);
      return true;
    }
    std::vector<u8> bytes(std::min<u32>(found->size - task.offset, kMost));
    games::common::EaSound sound;
    size_t at = 0;
    if (!in->second.ReadAt(*found, task.offset, bytes.data(), bytes.size()) || !games::common::ReadEaStream(bytes, at, sound) || sound.rate <= 0 || sound.channels.empty()) return false;
    auto wave = std::make_shared<audio::Wave>();
    wave->rate = sound.rate;
    task.saying->seconds = static_cast<float>(sound.channels[0].size()) / static_cast<float>(sound.rate);
    wave->channels = std::move(sound.channels);
    auto patch = std::make_shared<audio::Patch>();
    audio::Layer& layer = patch->layers.emplace_back();
    layer.wave = std::move(wave);
    layer.volume = sound.volume;
    task.saying->patch = std::move(patch);
    return true;
  }

  std::map<std::string, games::common::EaArchive> archives_;  // the worker's own: one is for one thread at a time
  std::mutex lock_;
  std::condition_variable more_, done_;
  std::deque<Task> work_;
  bool ends_ = false;
  std::thread worker_;
};

// The game's sound library, over the stage: what it is told of a sound in a step reaches the stage at the end of it.
class Library final : public game::cSoundLibrary {
public:
  ~Library() override {
    if (stage_) Forget();
  }
  std::map<int, Patches> banks;
  std::map<u32, Patches> courseBanks;  // the sections' own, by their resource ids
  std::string filesDir;
  games::common::EaArchive audio;  // AUDIO.BIG
  std::vector<SongEntry> songs;
  std::shared_ptr<Song> song;
  int songNumber = -1;
  u32 songsStarted = 0;

  void Reach(Stage& stage) { stage_ = &stage; }
  // While the race still loads: finding the thousands of speech files takes a slow disk a while, and so does reading what the
  // game asks for in the race's first step: where each thing that is said is, and what the crowd does.
  void ReadAhead() {
    size_t size = 0;
    for (const char* name : kSpeechArchives) (void)SpeechArchive(name);
    for (const char* name : {"|data\\speech\\char\\headers.big", "|data\\speech\\char\\langhead.big"}) (void)FILE_loadz(name, &size);
    for (const games::common::EaArchive::File& f : audio.Files()) {
      if (Fold(f.path).ends_with(".eam")) (void)FILE_load(("|" + f.path).c_str(), &size);
    }
  }
  double clock = 0.0;  // seconds the library has been going (TIMER_gettick)

  void Forget() {
    STREAM_purge();
    StopOwn();
  }
  // Only what it plays itself: another game's sounds can be on the stage as well, those of the riders or of the course.
  void StopOwn() {
    for (const auto& [handle, s] : sounds_) stage_->Stop(s.id, 0.02f);
    if (song) stage_->SetMusic(nullptr, 0.0f);
    song.reset();
    sounds_.clear();
  }
  void Flush() {
    for (auto it = sounds_.begin(); it != sounds_.end();) {
      Sound& s = it->second;
      if (s.patch) {
        s.id = s.stop >= 0.0f ? 0 : stage_->Play(s.patch, Now(s));
        s.patch = nullptr;
      } else if (s.changed) {
        const Stage::Playing now = Now(s);
        stage_->Change(s.id, now.volume, now.pitch, now.azimuth);
      }
      if (s.stop >= 0.0f && !s.stopped) stage_->Stop(s.id, s.stop), s.stopped = true;
      s.changed = false;
      it = stage_->Plays(s.id) ? std::next(it) : sounds_.erase(it);
    }
    // What is said, one after another.
    while (!said_.empty() && said_.front().saying->ready < 0) said_.pop_front();
    if (!said_.empty() && stage_->Waits()) reader_.Wait(said_.front().saying->ready);
    if (!STREAM_playing() && !said_.empty() && said_.front().saying->ready > 0) {
      const Said& next = said_.front();
      saying_ = stage_->Play(next.saying->patch, {.volume = std::clamp(next.volume, 0.0f, 1.0f) * master_, .azimuth = Around(next.azimuth), .group = Stage::Group::Voice});
      sayingHandle_ = next.handle;
      sayingEnds_ = clock + next.saying->seconds;
      said_.pop_front();
    }
  }

  // SNDBANKI_playpatch: the layers that take the key and velocity, at the key's pitch and as loud as the velocity.
  int SNDBANK_play(int bank, int patch, const game::SNDPLAYOPTS* opts) override {
    const auto from = banks.find(bank);
    if (from == banks.end() || patch < 0 || static_cast<size_t>(patch) >= from->second.size() || !from->second[static_cast<size_t>(patch)].patch) {
      if (missing_.insert({bank, patch}).second) log::Debug("SSX 3: sound {} of bank {} isn't there ({})", patch, bank, from == banks.end() ? "nor is the bank" : std::format("of {}", from->second.size()));
      return -1;
    }
    const BankSound& sound = from->second[static_cast<size_t>(patch)];
    const int key = std::clamp<int>(opts->keynum, 0, 127), velocity = std::clamp<int>(opts->velocity, 0, 127);
    std::shared_ptr<const audio::Patch> played = sound.patch;
    Sound s{.voice = bank == kGruntBank, .volume = opts->vol, .pitch = opts->pitchmult, .azimuth = opts->azimuth};
    if (!sound.AllKeys()) {
      auto some = std::make_shared<audio::Patch>();
      some->randomCents = sound.patch->randomCents;
      for (size_t i = 0; i < sound.keys.size() && i < sound.patch->layers.size(); ++i) {
        const BankSound::Keys& k = sound.keys[i];
        if (key >= k.keyMin && key <= k.keyMax && velocity >= k.velocityMin && velocity <= k.velocityMax) some->layers.push_back(sound.patch->layers[i]);
      }
      if (some->layers.empty()) return -1;
      played = std::move(some);
    }
    for (const BankSound::Keys& k : sound.keys) s.bendCents = std::max(s.bendCents, k.bendCents), s.releaseSeconds = std::max(s.releaseSeconds, k.releaseSeconds);
    s.patch = std::move(played);
    s.keyPitch = std::exp2(static_cast<float>(key - 60) / 12.0f);
    s.loudness = static_cast<float>(velocity) / kFull;
    s.bend = std::clamp<int>(opts->bend, 0, 127);
    const int handle = next_++;
    sounds_[handle] = std::move(s);
    return handle;
  }
  int SNDover(int handle) override {
    const auto it = sounds_.find(handle);
    return it == sounds_.end() || (!it->second.patch && !stage_->Plays(it->second.id)) ? 1 : 0;
  }
  void SNDstop(int handle) override { SNDautovol(handle, 0, -1); }
  void SNDvol(int handle, int vol) override {
    if (Sound* s = Find(handle)) s->volume = vol, s->changed = true;
  }
  void SNDautovol(int handle, int ticks, int vol) override {
    if (vol >= 0) return SNDvol(handle, vol);
    if (Sound* s = Find(handle)) s->stop = static_cast<float>(ticks) / 100.0f;
  }
  void SND3dpos(int handle, int azimuth, int) override {
    if (Sound* s = Find(handle)) s->azimuth = azimuth, s->changed = true;
  }
  void SNDpitchmult(int handle, int mult) override {
    if (Sound* s = Find(handle)) s->pitch = mult, s->changed = true;
  }
  void SNDpitchbend(int handle, int bend) override {
    if (Sound* s = Find(handle)) s->bend = std::clamp(bend, 0, 127), s->changed = true;
  }
  void SNDrelease(int handle) override {
    if (Sound* s = Find(handle)) s->stop = std::max(s->releaseSeconds, 0.0f);
  }
  // "|name" is in AUDIO.BIG, anything else among the install's files, whose names are in capitals.
  const char* FILE_load(const char* name, size_t* size) override {
    std::string path(name ? name : "");
    const bool archived = !path.empty() && path[0] == '|';
    if (archived) path.erase(0, 1);
    std::replace(path.begin(), path.end(), '\\', '/');
    if (archived) path = Fold(path);
    else std::transform(path.begin(), path.end(), path.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    auto it = files_.find(path);
    if (it == files_.end()) {
      constexpr u32 kMost = 1u << 20;
      const games::common::EaArchive::File* found = archived ? audio.Find(path) : nullptr;
      std::vector<u8> bytes;
      const bool read = archived ? found && found->size <= kMost && audio.Read(*found, bytes) : platform::ReadFile(platform::JoinPath(filesDir, path), bytes);
      if (!read || bytes.size() > kMost) {
        if (unreadable_.insert(path).second) log::Warn("SSX 3: the sound file {} can't be read", path);
        return nullptr;
      }
      it = files_.emplace(path, std::vector<char>(bytes.begin(), bytes.end())).first;
    }
    *size = it->second.size();
    return it->second.data();
  }
  const char* FILE_data(const char* data, size_t* size) override {
    for (const auto& [name, bytes] : files_) {
      if (bytes.data() == data && data) return *size = bytes.size(), data;
    }
    return nullptr;
  }
  void SNDmastervol(int vol) override { master_ = static_cast<float>(vol) / kFull; }

  // The speech files: from the archive that has them, with the zeroed margin the speech library may go into.
  const char* FILE_loadz(const char* name, size_t* size) override {
    std::string path(name ? name : "");
    if (path.empty() || path[0] != '|') return nullptr;  // the speech system's are all in the game's archives
    path.erase(0, 1);
    std::replace(path.begin(), path.end(), '\\', '/');
    auto it = speech_.find(path);
    if (it == speech_.end()) {
      constexpr u32 kMost = 1u << 20;
      std::vector<u8> read;
      if (!ReadSpeech(path, kMost, read)) {
        if (unreadable_.insert(path).second) log::Warn("SSX 3: the speech file {} can't be read", path);
        return nullptr;
      }
      std::vector<char> bytes(read.size() + game::kSpeechMargin);
      std::copy(read.begin(), read.end(), bytes.begin());
      it = speech_.emplace(path, SpeechFile{std::move(bytes), read.size(), {}}).first;
      games::common::ReadBigArchive({reinterpret_cast<const u8*>(it->second.bytes.data()), it->second.size}, it->second.members);
    }
    *size = it->second.size;
    return it->second.bytes.data();
  }
  bool FILE_holds(const void* data, size_t size) override {
    const auto at = reinterpret_cast<uintptr_t>(data);
    for (const auto& [name, f] : speech_) {
      const auto from = reinterpret_cast<uintptr_t>(f.bytes.data());
      if (at >= from && at - from <= f.bytes.size() && size <= f.bytes.size() - (at - from)) return true;
    }
    return false;
  }
  int BIG_count(const char* big) override {
    const SpeechFile* f = Speech(big);
    return f ? static_cast<int>(f->members.size()) : 0;
  }
  const char* BIG_entry(const char* big, int index, const char** name) override {
    const SpeechFile* f = Speech(big);
    if (!f || index < 0 || static_cast<size_t>(index) >= f->members.size()) return nullptr;
    const games::common::BigMember& m = f->members[static_cast<size_t>(index)];
    if (m.compressed || u64{m.offset} + m.size > f->size) return nullptr;
    *name = m.path.c_str();
    return big + m.offset;
  }
  const char* BIG_locate(const char* big, const char* name) override {
    const SpeechFile* f = Speech(big);
    const games::common::BigMember* m = f && name ? games::common::FindBigMember(f->members, name) : nullptr;
    return m && !m->compressed && u64{m->offset} + m->size <= f->size ? big + m->offset : nullptr;
  }

  // A sound of a speech file: "data/audio/speech.big|data\\speech\\char\\Arcade_Uber.dat" at offset, an EA stream.
  int STREAM_queue(const char* name, int offset, float volume, int azimuth) override {
    const std::string key = std::string(name ? name : "") + "@" + std::to_string(offset);
    auto it = sayings_.find(key);
    if (it == sayings_.end()) it = sayings_.emplace(key, ReadSaying(name ? name : "", offset)).first;
    if (!it->second || it->second->ready < 0) return -1;
    log::Detail("SSX 3: says {} at {}", name, offset);
    const int handle = next_++;
    said_.push_back({handle, it->second, volume, azimuth});
    return handle;
  }
  int STREAM_requests() override { return static_cast<int>(said_.size()) + (STREAM_playing() ? 1 : 0); }
  bool STREAM_playing() override { return saying_ != 0 && stage_->Plays(saying_); }
  float STREAM_timeremaining() override { return STREAM_playing() ? static_cast<float>(std::max(0.0, sayingEnds_ - clock) * 1000.0) : 0.0f; }
  int STREAM_current() override { return STREAM_playing() ? sayingHandle_ : -1; }
  void STREAM_purge() override {
    said_.clear();
    if (saying_) stage_->Stop(saying_, 0.02f);
    saying_ = 0, sayingHandle_ = -1;
  }
  unsigned int TIMER_gettick() override { return static_cast<unsigned int>(clock * 1000.0); }
  // In the bank folder (mSwapBasePath): data\audio\<name>.bnk in AUDIO.BIG. The game's slot holds 0x19000 bytes.
  bool BANK_LoadCourse(int bank, unsigned int id) override {
    const auto it = courseBanks.find(id);
    // A section without sounds has an empty bank: the one there is stays (the world here holds more sections at once
    // than the game's streaming does, so the last one to come is often not the one ridden on).
    if (it == courseBanks.end() || it->second.empty()) return false;
    banks[bank] = it->second;
    return true;
  }
  void BANK_Forget(int bank) override { banks.erase(bank); }

  bool BANK_LoadNamed(int bank, const char* name) override {
    if (unreadable_.contains(name)) return false;
    std::shared_ptr<SwapBank>& swap = swaps_[name];
    if (!swap) swap = reader_.ReadSwapBank(filesDir, std::string("data/audio/") + name + ".bnk");
    if (stage_->Waits()) reader_.Wait(swap->ready);
    const int ready = swap->ready;
    if (ready == 0) return false;
    if (ready > 0) banks[bank] = std::move(swap->sounds);
    else unreadable_.insert(name);
    swaps_.erase(name);
    return ready > 0;
  }

  void SongStart(int number) override {
    songNumber = number;
    ++songsStarted;
    song = std::make_shared<Song>(filesDir, songs[static_cast<size_t>(number)]);
    stage_->SetMusic(song, 0.0f);
  }
  void SongEvent(int value) override {
    if (song) song->Happens(value);
  }
  void SongControl(int value) override {
    if (song) song->SetGoing(value);
  }
  void SongVolume(int vol) override {
    if (!song) return;  // it is another game's
    stage_->SetMusicVolume(master_);
    song->SetVolume(static_cast<float>(vol) / kFull);
  }
  bool SongLoops() override { return song && song->ReadyLoops(); }
  void SongLoopVolume(int percent) override {
    if (song) song->SetLoopVolume(static_cast<float>(percent) * 0.01f);
  }
  void SongPause(bool paused) override {
    if (song) song->Pause(paused);
  }

private:
  static constexpr float kFull = 127.0f;
  static std::string Fold(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
    return text;
  }
  struct Sound {
    std::shared_ptr<const audio::Patch> patch;  // until it plays
    Stage::Id id = 0;
    bool voice = false, changed = false, stopped = false;
    int volume = 127, pitch = 0x1000, azimuth = 0;
    float stop = -1.0f;  // seconds to fade away in, or less than 0
    // Played as a note: the key's pitch, the velocity's loudness, the bend (64 for none) and how far it goes.
    float keyPitch = 1.0f, loudness = 1.0f, bendCents = 0.0f, releaseSeconds = -1.0f;
    int bend = 64;
  };
  Sound* Find(int handle) {
    const auto it = sounds_.find(handle);
    return it == sounds_.end() ? nullptr : &it->second;
  }
  static float Around(int azimuth) { return static_cast<float>(azimuth & 0xFFFF) / 65536.0f * 6.2831853f; }
  Stage::Playing Now(const Sound& s) const {
    const float bend = static_cast<float>(s.bend - 64) * s.bendCents / 64.0f;  // iSNDcalcpitch
    return {.volume = std::clamp(static_cast<float>(s.volume) / kFull, 0.0f, 1.0f) * s.loudness * master_,
            .pitch = static_cast<float>(s.pitch) / 4096.0f * s.keyPitch * std::exp2(bend / 1200.0f),
            .azimuth = Around(s.azimuth), .group = s.voice ? Stage::Group::Voice : Stage::Group::Effects};
  }

  // The game's archives that "|name" files are in, as its file system has them open: the sounds, then the speech.
  games::common::EaArchive* SpeechArchive(std::string_view file) {
    if (file == "DATA/AUDIO/AUDIO.BIG") return &audio;
    const auto [found, added] = talk_.try_emplace(std::string(file));
    if (added) (void)found->second.Open(platform::JoinPath(filesDir, std::string(file)));  // one without is asked for what isn't there
    return &found->second;
  }
  bool ReadSpeech(const std::string& path, u32 most, std::vector<u8>& out) {
    for (const char* name : kSpeechArchives) {
      games::common::EaArchive& a = *SpeechArchive(name);
      if (const games::common::EaArchive::File* f = a.Find(path)) return f->size <= most && a.Read(*f, out);
    }
    return false;
  }
  struct SpeechFile {
    std::vector<char> bytes;  // the file, then the margin
    size_t size = 0;          // of the file
    std::vector<games::common::BigMember> members;  // if it is an archive
  };
  const SpeechFile* Speech(const char* data) const {
    for (const auto& [name, f] : speech_) {
      if (f.bytes.data() == data && data) return &f;
    }
    return nullptr;
  }
  // Null if there is no such thing; it is read meanwhile.
  std::shared_ptr<Saying> ReadSaying(const std::string& name, int offset) {
    const size_t bar = name.find('|');
    std::string archive = name.substr(0, bar), path = bar == std::string::npos ? "" : name.substr(bar + 1);
    std::transform(archive.begin(), archive.end(), archive.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
    std::replace(path.begin(), path.end(), '\\', '/');
    const bool known = std::find(std::begin(kSpeechArchives), std::end(kSpeechArchives), archive) != std::end(kSpeechArchives);
    const games::common::EaArchive::File* found = known ? SpeechArchive(archive)->Find(path) : nullptr;
    if (!found || offset < 0 || static_cast<u32>(offset) >= found->size) {
      if (unreadable_.insert(name).second) log::Warn("SSX 3: what is said in {} can't be found", name);
      return nullptr;
    }
    return reader_.ReadSaying(filesDir, std::move(archive), std::move(path), static_cast<u32>(offset));
  }
  struct Said {
    int handle;
    std::shared_ptr<Saying> saying;
    float volume;
    int azimuth;  // as SNDPLAYOPTS'
  };

  Stage* stage_ = nullptr;
  std::set<std::string> unreadable_;  // banks, said once
  std::set<std::pair<int, int>> missing_;  // sounds asked for that no bank has, said once
  std::map<std::string, games::common::EaArchive> talk_;  // by their paths
  std::map<std::string, SpeechFile> speech_;  // FILE_loadz's
  std::map<std::string, std::shared_ptr<Saying>> sayings_;
  std::map<std::string, std::shared_ptr<SwapBank>> swaps_;  // that are asked for
  Reader reader_;
  std::deque<Said> said_;  // still to be said
  Stage::Id saying_ = 0;
  int sayingHandle_ = -1;
  double sayingEnds_ = 0.0;
  std::map<int, Sound> sounds_;
  std::map<std::string, std::vector<char>> files_;  // FILE_load's
  int next_ = 0;
  float master_ = 1.0f;
};

// --- The course's own sounds ---

// The trigger settings (data/config/watrig.adl, cWorldTriggerManager::LoadTriggerInfo), checked as the game's code trusts
// them: each type's settings whole and a swap bank's name short enough for the game's 31 bytes. Empty if they aren't.
std::vector<u8> ReadTriggers(std::vector<u8> file, i32* count) {
  const Bytes d(file);
  *count = 0;
  if (!d.Has(0, 0xC) || d.U8(0) != 0 || d.I32(8) < 0) return {};
  size_t at = 0xC;
  for (i32 i = 0; i < d.I32(8); ++i) {
    const i32 type = d.I32(at);
    const size_t size = type == game::eTRIGGERTYPE_Banked ? 0x18 : type == game::eTRIGGERTYPE_Random ? 0x38 : type == game::eTRIGGERTYPE_Swap ? 0x30 : type == game::eTRIGGERTYPE_Advanced ? 0x10 : 0;
    if (size == 0 || !d.Has(at, size)) return {};
    if (type == game::eTRIGGERTYPE_Swap && std::memchr(file.data() + at + 0x10, 0, 31) == nullptr) return {};
    at += size;
  }
  *count = d.I32(8) + 2;
  return file;
}

// A section's things that sound, each where it stands (cWorldSound::ResolveAudioFile).
void ReadAreas(std::vector<u8>& file, const SceneThings& things, i32 triggers, std::vector<game::tInstanceAudio>& out) {
  for (const SoundingThing& t : CheckSoundingThings(file, things.Stands(), triggers)) {
    const std::array<float, 3>& at = things.Stands().at(t.id);
    game::tInstanceAudio& a = out.emplace_back();
    a.ObjectRef = static_cast<int>(t.id);
    a.Origin = game::t3Vector(at[0], at[1], at[2]);
    a.Unknown10 = reinterpret_cast<game::tInstanceAudioData*>(file.data() + t.at);
  }
}

// --- The race ---

class Sounds final : public online::RideSounds {
public:
  explicit Sounds(bool courseOnly = false) : courseOnly_(courseOnly) {}
  bool Load(const std::string& filesDir, std::string_view courseId, std::string_view characterId, const online::CourseDetails* details, std::string* error) {
    const auto fail = [&](const char* why) {
      if (error) *error = why;
      return false;
    };
    if (std::string why; !library_.audio.Open(platform::JoinPath(filesDir, "DATA/AUDIO/AUDIO.BIG"), &why)) return fail("the game's sounds can't be read");
    std::vector<u8> bytes;
    for (const Bank& b : kBanks) {
      const games::common::EaArchive::File* bank = library_.audio.Find(b.file);
      if (!bank || bank->size > (8u << 20)) return fail("a bank of the game's sounds is missing");
      if (!library_.audio.Read(*bank, bytes)) return fail("a bank of the game's sounds can't be read");
      AddBank(b.number, bytes);
    }
    const std::string_view rider = characterId.substr(std::min(characterId.rfind('/') + 1, characterId.size()));
    // Another game's rider of the same name has their voice from here.
    for (const games::ssx3::EventCharacter& c : games::ssx3::EventCharacters()) {
      if (rider == c.artKey) identity_ = c.id;
    }
    for (const Grunts& g : kGrunts) {  // cSSXAudio::LoadGruntBank
      if (game::GetGruntIdentity(identity_) != g.identity) continue;
      if (platform::ReadFile(platform::JoinPath(filesDir, std::string("DATA/AUDIO/") + g.file), bytes)) AddBank(kGruntBank, bytes);
    }
    // The others', all in one bank (cSSXAudio::LoadGruntBank).
    if (!courseOnly_ && platform::ReadFile(platform::JoinPath(filesDir, "DATA/AUDIO/GRNT_AI.BNK"), bytes)) AddBank(kOthersGruntBank, bytes);
    library_.filesDir = filesDir;
    // The game reads its lists as the race begins, which a slow disk would hold up: now they are at hand.
    for (const platform::DirectoryEntry& e : platform::ListDirectory(platform::JoinPath(filesDir, "DATA/CONFIG"))) {
      if (!e.isDirectory && e.size < (1u << 20) && e.name.ends_with(".INF")) (void)platform::ReadFile(platform::JoinPath(filesDir, "DATA/CONFIG/" + e.name), bytes);
    }
    if (!courseOnly_ && platform::ReadFile(platform::JoinPath(filesDir, "DATA/CONFIG/MUSIC.INF"), bytes)) library_.songs = ReadSongs({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    library_.ReadAhead();
    if (!courseOnly_ && library_.songs.empty()) log::Warn("SSX 3: no songs for this race");
    group_ = GroupOf(courseId);
    location_ = online::ContentGame(courseId) == "ssx3" ? static_cast<int>(LocationOf(courseId)) : -1;  // another game's has no announcement
    if (details && std::string_view(details->GameId()) == "ssx3" && platform::ReadFile(platform::JoinPath(filesDir, "DATA/CONFIG/WATRIG.ADL"), bytes)) {
      triggers_ = ReadTriggers(std::move(bytes), &numTriggers_);
      const SceneThings& things = static_cast<const SceneThings&>(*details);
      if (courseOnly_) location_ = things.Location();
      areaFiles_.assign(things.SoundFiles().begin(), things.SoundFiles().end());
      for (std::vector<u8>& areas : areaFiles_) ReadAreas(areas, things, numTriggers_, areas_);
      std::vector<std::pair<const std::vector<u8>*, Patches*>> banks;
      for (const auto& [id, bank] : things.Banks()) banks.emplace_back(&bank, &library_.courseBanks[id]);
      AtOnce(banks.size(), [&](size_t i) { *banks[i].second = ReadBank(*banks[i].first); });
      log::Debug("SSX 3: {} things on the course sound, with {} kinds of sound", areas_.size(), numTriggers_);
    }
    return true;
  }

  bool Announces() const override { return location_ >= 0; }  // he calls the places by their names
  bool Talks() const override { return talks_; }

  void SetLook(std::span<const std::string> chosen) override {
    dj_ = std::find(chosen.begin(), chosen.end(), kDjSpeech) != chosen.end();
    if (world_) world_->DJ = dj_;
  }

  // cSSXAudio::InGameInit, as it is for a single event.
  void Begin(Stage& stage) override {
    library_.Reach(stage);
    library_.Forget();
    const int lastSong = audio_ ? audio_->Unknown62A4 : -1;
    const bool again = audio_ != nullptr;
    audio_.reset();
    world_ = std::make_unique<game::cSoundWorld>();
    world_->Library = &library_;
    world_->SongGroup = group_;
    world_->Location = location_;
    world_->DJ = dj_ && !courseOnly_;
    world_->Rider.Identity = identity_;
    world_->NumViews = static_cast<int>(players_);
    game::SoundWorld = world_.get();
    audio_ = std::make_unique<game::cSSXAudio>();
    world_->Audio = audio_.get();
    game::SNDmidiinit();
    game::gpCrowdSys = audio_.get();
    // The speech system (cSSXAudio's constructor): one channel, of the speech in data/config/speech.inf's [CHAR]. The speech
    // library is the game's, which keeps what it knows for the whole program: there is one race at a time.
    game::gpSpeechSys = audio_.get();
    audio_->SPEECH_Begin();
    audio_->SPEECH_Init();
    audio_->SPEECH_CreateChannel(0, 0, "CHAR", audio_->GetCurrAppliedVolumePtr(game::keVolumeControl_Character, 0), 1, -1);
    char config[] = "data\\config\\crowd.inf";
    audio_->LoadMixes();
    // InGameLoad's: a crowd for each view. How many there are is only told with a step for the course alone (StepCourse).
    audio_->CROWD_Init(config, "WORLD", courseOnly_ ? static_cast<int>(game::kMostViews) : world_->NumViews, kCrowdBank);
    if (!triggers_.empty()) world_->Triggers.LoadTriggerInfo(reinterpret_cast<char*>(triggers_.data()));
    world_->WorldSound.Areas = areas_;
    for (game::tInstanceAudio& a : world_->WorldSound.Areas) world_->WorldSound.CalcInstAudioBoundingBox(&a, a.Min, a.Max);
    game::gWorldTriggerManager = &world_->Triggers;
    library_.banks.erase(8), library_.banks.erase(9);
    for (const u32 id : attached_) audio_->AttachAudioBank(id);
    audio_->Unknown62A4 = lastSong;
    for (const SongEntry& s : library_.songs) {
      game::tSong song{.mPathLevel = static_cast<int>(std::lround(s.level * 100.0f)), .mDuckToLoops = s.ducks ? 1 : 0, .mSEDValue = s.dj};
      for (const int kind : s.kinds) {
        if (kind >= 0 && kind < 5) song.Groups[kind] = true;
      }
      audio_->mSongs.push_back(song);
      audio_->mNumFESongs = audio_->mNumSongs = static_cast<int>(audio_->mSongs.size());
      audio_->MUSIC_AddActiveSong(audio_->mNumSongs - 1);
    }
    if (again) audio_->PlayHistoryAdd(0, 0, -1, 0, 0);  // RestartEvent's: the DJ opened it before
    began_ = false, talks_ = false;
    done_.clear();
    painted_.reset();
    watched_ = 0, watches_ = false;
    remarks_.clear();
    clock_ = 0.0;
    ticks_ = 0.0f;
    if (audio_->mNumSongs > 0) {
      audio_->PickRandomSong();
      audio_->StartEventMusic(0x24);
      log::Info("SSX 3: the song is {}", Utf8(library_.songs[static_cast<size_t>(library_.songNumber)].title));
    }
  }

  void Play(i32 sound, audio::Stage& stage) override {
    if (!audio_ || sound < 0 || sound >= game::keMenuSoundType_Num) return;
    Enter(stage);
    audio_->MenuSound(static_cast<game::eMenuSoundType>(sound));
    if (world_->Paused) library_.Flush();  // no step comes to do it
  }

  std::shared_ptr<const online::SongPlaying> Playing() const override {
    if (!library_.song) return nullptr;
    if (!playing_ || playing_->turn != library_.songsStarted) {
      const SongEntry& s = library_.songs[static_cast<size_t>(library_.songNumber)];
      playing_ = std::make_shared<online::SongPlaying>(online::SongPlaying{Utf8(s.title), Utf8(s.artist), Utf8(s.album), library_.songsStarted});
    }
    return playing_;
  }

  void Step(const online::SoundMoment& now, Stage& stage) override {
    if (!audio_ || !now.rider.details || std::string_view(now.rider.details->GameId()) != "ssx3") return;
    const RideShow& show = static_cast<const RideShow&>(*now.rider.details);
    world_->LeftAndRight = now.leftAndRight;
    Enter(stage);
    library_.clock += now.step;
    world_->Race = now.event == online::EventKind::Race;
    countsPoints_ = now.event != online::EventKind::TimeChallenge;
    world_->TalkedOver = now.talkedOver;
    world_->Freeride = now.event == online::EventKind::Freeride && location_ >= 0;
    world_->Rider.RaceRanking = now.standing - 1;
    Look(now, show);
    Others(now);
    Watches(now);
    if (!began_) {  // cSSXAudio::StartEvent's, as for the game's single events and multiplayer
      audio_->BeginAllRiderSound();
      if (world_->Location >= 0) audio_->PlayPAVenueIntro();
    }
    HearCourse();
    Race(now);
    FollowWatched();
    for (const RideNoise::Call& call : show.noise.calls) Tell(call, world_->Rider);
    for (size_t i = 0; i < heard_.size(); ++i) {
      for (const RideNoise::Call& call : heard_[i]) Tell(call, world_->Others[i]);
    }
    RunOn(now.step);
    // cSSXAudio::UpdateAudioWorldPainter, each step of the ride; not before the gate opens or after the finish, when the song
    // follows the race, unless it is somebody's who is watched.
    const bool rides = now.phase == online::RidePhase::Riding && std::find(done_.begin(), done_.end(), true) == done_.end();
    if (painted_ && now.clock >= 0.0 && (now.watched ? now.watched->rides : rides)) {
      audio_->ReactToWPMusicEvent(audio_->GetMusicRider(), painted_->type, painted_->value);
      audio_->ReactToWPMixEvent(painted_->mix);
    }
    talks_ = audio_->IsDJTalking() != 0;
    Finish(now.step);
  }

  // For the course alone: nothing is known of its riders but what they did to it (RideShow's noise, null for nothing).
  void StepCourse(const RideShow* show, std::span<const online::CameraView> ears, float step, Stage& stage) {
    if (!audio_ || ears.empty()) return;
    Enter(stage);
    library_.clock += step;
    RideShow still;
    if (show) still = *show;
    still.noise.motion = game::MS_Static;
    still.boost = 0.0f;
    online::RiderState nobody;
    online::SoundMoment now{.rider = nobody, .ear = ears[0], .phase = online::RidePhase::Riding, .step = step};
    Look(now, still);
    world_->NumViews = static_cast<int>(std::min<size_t>(ears.size(), game::kMostViews));
    for (int v = 1; v < world_->NumViews; ++v) LookFrom(ears[static_cast<size_t>(v)], v);
    HearCourse();
    if (still.noise.gateDrops) {
      audio_->GateDropSFX();
      log::Detail("SSX 3: the starting gate drops for another game's riders");
    }
    for (const RideNoise::Call& call : still.noise.calls) {
      switch (static_cast<game::eSoundCall>(call.what)) {
        case game::kSC_WorldSound: case game::kSC_AttachSound: case game::kSC_MoveAttached: case game::kSC_DetachSound: case game::kSC_CollisionSound:
        case game::kSC_AttachAudioBank: case game::kSC_UnAttachAudioBank: case game::kSC_Section: case game::kSC_Avalanche: case game::kSC_PlayThunder: break;
        default: continue;
      }
      if (static_cast<game::eSoundCall>(call.what) != game::kSC_CollisionSound) {
        Tell(call, world_->Rider);
        continue;
      }
      // Whoever hit it is where it says.
      const game::t4Vector at = world_->Rider.Orientation.P, velocity = world_->Rider.Velocity;
      world_->Rider.Orientation.P = At(call), world_->Rider.Velocity = game::t4Vector(call.a, 0.0f, 0.0f, 0.0f);
      RideNoise::Call hit = call;
      hit.with = 0, hit.with2 = call.with;
      Tell(hit, world_->Rider);
      world_->Rider.Orientation.P = at, world_->Rider.Velocity = velocity;
    }
    RunOn(step);
    Finish(step);
  }

  void SetPlayers(size_t players) override { players_ = std::clamp<size_t>(players, 1, game::kMostViews); }
  void SetVoiced(std::vector<bool> riders) override { voiced_ = std::move(riders); }
  std::vector<online::Remark> TakeRemarks() override { return std::exchange(remarks_, {}); }

  void Pause(bool paused, Stage& stage) override {
    if (!audio_) return;
    Enter(stage);
    world_->Paused = paused;
    if (paused) audio_->PauseAudio();
    else audio_->ResumeAudio();
    library_.Flush();
  }

private:
  // What the camera is in on the course (cGame's update, then its render).
  void HearCourse() {
    for (int v = 0; v < world_->NumViews; ++v) world_->WorldSound.TriggerWorldAudio(world_->Views[v].CameraPos, v);
    world_->Triggers.Update();
    for (const game::cWorldTriggerInstance& t : world_->Triggers.m_aWorldTriggerInstances) {
      const bool on = t.InUse() && t.m_iAudioHandle >= 0;
      if (on && !heardThings_.contains(t.m_iObjectRef << 4 | t.m_iVolNum)) log::Detail("SSX 3: thing {:x} sounds, kind {}", t.m_iObjectRef, t.m_eAudioTrigger);
      if (on) heardThings_.insert(t.m_iObjectRef << 4 | t.m_iVolNum);
    }
  }
  // A hundred times a second, whatever the race's steps are.
  void RunOn(float step) {
    for (ticks_ += step * 100.0f; ticks_ >= 1.0f; ticks_ -= 1.0f) audio_->MONITOR_Update(), game::SNDI_midiserver();
  }
  void Finish(float step) {
    audio_->Update(step);
    game::sSoundNotes.CrowdLevel = audio_->GetInstanceIntensity(0);
    library_.Flush();
    Pass(nullptr, nullptr);
    began_ = true;
  }

  void AddBank(int number, std::span<const u8> bytes) { library_.banks[number] = ReadBank(bytes); }

  // Which songs suit the event (cSSXAudio::GetSongGroup). Another game's course is a race.
  static int GroupOf(std::string_view courseId) {
    const std::string_view code = courseId.substr(std::min(courseId.rfind('/') + 1, courseId.size()));
    for (const games::ssx3::EventCourse& c : games::ssx3::EventCourses()) {
      if (online::ContentGame(courseId) != "ssx3" || code != c.code) continue;
      using games::ssx3::CourseType;
      return c.type == CourseType::Slopestyle ? 1 : c.type == CourseType::BigAir ? 2 : c.type == CourseType::HalfPipe ? 3 : c.type == CourseType::Backcountry ? 4 : 0;
    }
    return 0;
  }

  void Enter(Stage& stage) {
    library_.Reach(stage);
    game::SoundWorld = world_.get();
    game::gWorldTriggerManager = world_ ? &world_->Triggers : nullptr;
  }

  // How a rider is now.
  static void Hear(game::cSoundRider& r, const RideNoise& n) {
    r.Motion = static_cast<game::eMotionState>(n.motion);
    r.SurfaceType = static_cast<game::eSurfaceType>(n.surface);
    r.Orientation.P = game::t4Vector(n.at.x, n.at.y, n.at.z, 1.0f);
    r.Velocity = game::t4Vector(n.velocity.x, n.velocity.y, n.velocity.z, 0.0f);
    r.AudioSpeed = n.speed, r.AudioPressure = n.pressure, r.AudioEdging = n.edging, r.AudioBraking = n.braking;
    r.LastLandSpeed = n.landed;
    r.UberStateSec = n.uberLeft;
    r.UberState = n.uber;
    r.StatLevel = n.level;
    r.Identity = n.identity, r.PathHeading = n.heading;
    r.AirPredictor.SimDone = n.flightKnown;
    r.AirPredictor.TotalAirTime = n.flight, r.AirPredictor.CurAirTime = n.flown, r.AirPredictor.ApexTime = n.top;
  }

  // How the player is now, and where they are heard from.
  void Look(const online::SoundMoment& now, const RideShow& show) {
    game::cSoundRider& r = world_->Rider;
    Hear(r, show.noise);
    r.Guest = Guest(0, r.Identity);
    HearOwn(r, show, now.phase);
    // For as long as anybody here rides.
    const auto rides = [](const auto& p) { return p.phase == online::RidePhase::Riding; };
    world_->State = rides(now) || std::any_of(now.players.begin(), now.players.end(), rides) ? 4 : 0;
    LookFrom(now.ear, 0);
  }
  // Who is watched, if anybody is: the music goes by how they ride, and the race is on for as long as they do.
  void Watches(const online::SoundMoment& now) {
    world_->Watched = 0;
    watches_ = false;
    if (!now.watched || now.watched->other >= world_->Others.size() || now.watched->other >= now.others.size()) return;
    const online::RiderState* const them = now.others[now.watched->other];
    if (!them) return;
    world_->Watched = static_cast<int>(now.watched->other) + 1;
    watches_ = now.watched->rides;
    if (watches_) world_->State = 4;
    game::cSoundRider& r = world_->Others[now.watched->other];
    const online::RiderFlight& f = them->flight;
    if (constexpr float kGravity = 9.81f; r.Motion == game::MS_Air && !r.AirPredictor.SimDone && f.landsIn > 0.0f && f.since < 60.0f) {
      // Their own machine's guess, which comes along for how they are shown.
      r.AirPredictor.SimDone = true;
      r.AirPredictor.CurAirTime = f.since, r.AirPredictor.TotalAirTime = f.since + f.landsIn;
      r.AirPredictor.ApexTime = f.since + std::max(them->velocity.z / kGravity, 0.0f);
    }
  }
  // After this player's finish the song has come to its end part: it goes on as in a race for whoever is watched, from the part of
  // the course they are on (Painted), and to its end again with them.
  void FollowWatched() {
    const int whom = watches_ ? world_->Watched : 0;
    if (whom == watched_) return;
    log::Debug("SSX 3: the music goes by rider {}{}", world_->Watched, whom ? "" : ", who doesn't ride any more");
    watched_ = whom;
    if (!whom) {
      audio_->MUSIC_EventIfChanged(10);  // OnFinishEvent's
      return;
    }
    painted_.reset();
    audio_->ReleaseMusicZone(nullptr);
    if (audio_->mSongPlaying) audio_->MUSIC_EventIfChanged(0);
    else audio_->StartEventMusic(0);
  }

  // What of a player here only the game's local human has.
  static void HearOwn(game::cSoundRider& r, const RideShow& show, online::RidePhase phase) {
    const RideNoise& n = show.noise;
    r.AvalancheNear = {.m_averagePosition = game::t4Vector(n.avalancheAt.x, n.avalancheAt.y, n.avalancheAt.z, 1.0f),
                       .m_averageScale = n.avalancheScale, .m_distance = n.avalancheDistance, .m_numNodes = n.avalancheParts};
    r.BoostBar = show.boost;
    for (const Effect& e : show.effects) {
      if (e.id == game::kHFX_CurrentPower && e.lasts > 0.0f) r.BoostBar = e.Part();
    }
    r.PostFinishSec = phase == online::RidePhase::Finished ? 0.0f : -1.0f;
  }
  // Where a view is heard from.
  void LookFrom(const online::CameraView& ear, int view) {
    const Vec3 right = ear.Right(), forward = ear.Forward(), up = Cross(right, forward), at = ear.position * 100.0f;
    const auto three = [](Vec3 v) { return game::t3Vector(v.x, v.y, v.z); };
    game::cSoundWorld::tView& to = world_->Views[view];
    to.CamMat.Right = three(right), to.CamMat.Up = three(up), to.CamMat.Forward = three(forward), to.CamMat.P = three(at);
    to.CameraPos = game::t4Vector(at.x, at.y, at.z, 1.0f);
  }

  // The further players here are the game's local humans as well, each with a view. The others are as the game hears riders who
  // aren't its local human: their glide loops, landings, wipeouts and grunts, only
  // near the camera. Computer riders here say all they did; of those whom another machine moves, only how they move is
  // known, so lifting off and landing are made out from that.
  void Others(const online::SoundMoment& now) {
    while (world_->Others.size() < now.others.size()) {
      game::cSoundRider& r = world_->Others.emplace_back();
      const bool here = world_->Others.size() < static_cast<size_t>(world_->NumViews);
      r.Human = here, r.Local = here;
      r.AIIndex = static_cast<int>(std::min<size_t>(world_->Others.size(), PORT_MAX_RIDERS - 1));
      r.ViewIndex = here ? static_cast<int>(world_->Others.size()) : -1;
      r.Orientation.P = game::t4Vector(0.0f, 0.0f, -1.0e7f, 1.0f);  // nowhere to be heard until they are there
      r.Motion = game::MS_Static;
      if (began_) audio_->BeginRiderSound(&r);
    }
    for (size_t i = 0; i < now.players.size() && i + 1 < static_cast<size_t>(world_->NumViews); ++i) {
      LookFrom(now.players[i].ear, static_cast<int>(i) + 1);
      world_->Others[i].RaceRanking = now.players[i].standing - 1;
    }
    heard_.resize(world_->Others.size());
    fallSpeed_.resize(world_->Others.size());
    for (size_t i = 0; i < world_->Others.size(); ++i) {
      game::cSoundRider& r = world_->Others[i];
      heard_[i].clear();
      const online::RiderState* them = i < now.others.size() ? now.others[i] : nullptr;
      if (!them) {
        r.Motion = game::MS_Static;
        continue;
      }
      if (them->details && std::string_view(them->details->GameId()) == "ssx3") {
        const RideShow& show = static_cast<const RideShow&>(*them->details);
        const RideNoise& n = show.noise;
        Hear(r, n);
        if (r.isLocalHuman() && i < now.players.size()) HearOwn(r, show, now.players[i].phase);
        r.Guest = Guest(i + 1, r.Identity);
        heard_[i] = n.calls;
        continue;
      }
      const game::eMotionState was = r.Motion;
      const int doing = them->doing & 15;
      r.Motion = doing < game::MS_Num ? static_cast<game::eMotionState>(doing) : them->onRail ? game::MS_Railslide : them->inAir ? game::MS_Air : game::MS_Ground;
      const Vec3 at = them->board.offset * 100.0f, velocity = them->velocity * 100.0f;
      r.Orientation.P = game::t4Vector(at.x, at.y, at.z, 1.0f);
      r.Velocity = game::t4Vector(velocity.x, velocity.y, velocity.z, 0.0f);
      r.AudioSpeed = std::clamp(Length(velocity) / 3333.3335f, 0.0f, 1.0f);  // as cGroundMotion has it
      r.AudioPressure = 0.5f, r.AudioEdging = 0.0f, r.AudioBraking = 0.0f;
      const auto call = [&](game::eSoundCall what, float a) { heard_[i].push_back({what, a, 0, r.Motion, r.SurfaceType}); };
      if (was == game::MS_Ground && r.Motion == game::MS_Air) call(game::kSC_Lift, 0.0f);
      if (was == game::MS_Air && (r.Motion == game::MS_Ground || r.Motion == game::MS_Railslide)) {
        r.LastLandSpeed = std::abs(fallSpeed_[i]);
        call(game::kSC_Land, 0.0f);
      }
      fallSpeed_[i] = velocity.z;
    }
  }

  // The countdown, the gate and the finish (main/gamestate.cpp, cGFGateState).
  void Race(const online::SoundMoment& now) {
    const double before = began_ ? clock_ : now.clock - static_cast<double>(now.step);
    clock_ = now.clock;
    world_->RaceTicks = static_cast<int>(std::clamp(now.clock, -1.0e6, 1.0e6) * 60.0);
    if (now.starts) {
      for (const int count : {3, 2, 1}) {
        if (before < -count && now.clock >= -count) audio_->CountdownBeep(count);
      }
      if (before < 0.0 && now.clock >= 0.0) audio_->CountdownGateDrop();
    } else if (!began_) {
      audio_->MUSIC_EventIfChanged(0);
      if (world_->Freeride) audio_->MONITOR_Create(0, game::kCB_DJIntroCallback, nullptr, 4, audio_->MUSIC_GetSongSEDValue(), 0, 0);  // InGameInit's StartDJIntro
    }
    done_.resize(now.players.size() + 1);
    for (size_t p = 0; p < done_.size(); ++p) {
      if (done_[p] || (p ? now.players[p - 1].phase : now.phase) != online::RidePhase::Finished) continue;
      done_[p] = true;
      audio_->OnFinishEvent(world_->getRider(static_cast<int>(p)));
    }
  }

  // A rider by their number in the race: this player first, then the others as the race lists them.
  game::cSoundRider* RiderAt(int index) const {
    if (index < 0 || index > static_cast<int>(world_->Others.size())) return nullptr;
    return world_->getRider(index);
  }
  static game::t4Vector At(const RideNoise::Call& c) { return game::t4Vector(c.at.x, c.at.y, c.at.z, 1.0f); }

  // Whether the bank `id` would take the place of one that belongs to the section ridden on. The game has room for one
  // section's banks at a time and here several sections are there at once, so what comes last isn't what is heard: the
  // section under the rider is.
  bool HearsSection(int section, u32 id) const {
    const game::tResourceID come(id);
    if (section < 0 || static_cast<int>(come.m_Section) == section) return false;
    for (const u32 bank : attached_) {
      const game::tResourceID there(bank);
      const auto bytes = library_.courseBanks.find(bank);
      if (static_cast<int>(there.m_Section) == section && there.m_Index == come.m_Index && bytes != library_.courseBanks.end() && !bytes->second.empty()) return true;
    }
    return false;
  }

  // What guests would have said just now goes to their own game, one thing for each in a step: a cry is the least of it.
  // `call`: who had to do with it.
  void Pass(const RideNoise::Call* call, const game::cSoundRider* told) {
    using Kind = online::Remark::Kind;
    const auto numberOf = [&](const game::cSoundRider* r) {
      size_t i = 0;
      while (static_cast<int>(i) < world_->getNumRiders() && world_->getRider(static_cast<int>(i)) != r) ++i;
      return i;
    };
    for (const auto& said : std::exchange(world_->Remarks, {})) {
      online::Remark remark{.rider = numberOf(said.Rider)};
      switch (said.Event) {  // sound/ssxSpeech.cpp, by its functions
        case game::cSoundWorld::kGrunt: break;
        case 0x2077: remark.kind = Kind::Spun; break;                                // PlayBumpGrunt
        case 0x2078: case 0x207E: case 0x208F: remark.kind = Kind::IsHit; break;     // PlayBumpSpeech
        case 0x208A: case 0x208E: remark.kind = Kind::Hits; break;
        case 0x207D: case 0x207F: remark.kind = Kind::IsPassed; break;               // PositionChangeSpeech
        case 0x2080: case 0x2081: remark.kind = Kind::Passes; break;
        case 0x2083: case 0x2084: case 0x2091: remark.kind = Kind::LongJump; break;  // BigAirSpeech
        case 0x2082: case 0x209A: case 0x209C: remark.kind = Kind::Glad; break;      // PlayReactionSpeech
        case 0x2090: case 0x209B: case 0x209D: remark.kind = Kind::Thrilled; break;
        case 0x2088: case 0x20A0: case 0x20A1: case 0x20B8: remark.kind = Kind::Sorry; break;  // the end of a fall
        default: continue;
      }
      remark.other = remark.rider;
      if (call) {
        for (const game::cSoundRider* r : {told, static_cast<const game::cSoundRider*>(RiderAt(call->with)), static_cast<const game::cSoundRider*>(RiderAt(call->with2))}) {
          if (r && r != said.Rider && remark.other == remark.rider) remark.other = numberOf(r);
        }
      }
      const auto had = std::find_if(remarks_.begin(), remarks_.end(), [&](const online::Remark& r) { return r.rider == remark.rider; });
      if (had == remarks_.end()) remarks_.push_back(remark);
      else if (had->kind == Kind::Hurt) *had = remark;
    }
  }
  // Somebody the game has no voice for, and whose own game does.
  bool Guest(size_t rider, int identity) const { return identity >= 10 && rider < voiced_.size() && voiced_[rider]; }

  // What the ride told the game's sound system, with what the rider was on just then.
  void Tell(const RideNoise::Call& c, game::cSoundRider& rider) {
    game::cSSXAudio& a = *audio_;
    game::cSoundRider* r = &rider;  // what only the game's local human hears, its sound system's own code keeps to them
    const game::eMotionState motion = r->Motion;
    const game::eSurfaceType surface = r->SurfaceType;
    r->Motion = static_cast<game::eMotionState>(c.motion);
    r->SurfaceType = static_cast<game::eSurfaceType>(c.surface);
    const int uber = r->UberState;
    r->UberState = c.uber;
    const auto what = static_cast<game::eSoundCall>(c.what);
    if (what >= game::kSC_ChangePosition && what != game::kSC_MoveAttached && heardCalls_.insert({c.what, c.id, c.b}).second) {
      log::Detail("SSX 3: the course says {} of thing {:x}, {}", c.what, c.id, c.b);
    }
    switch (static_cast<game::eSoundCall>(c.what)) {
      case game::kSC_Lift: a.Lift(r); break;
      case game::kSC_Land: a.Land(r, c.a); break;
      case game::kSC_Wipeout: a.Wipeout(r, c.a); break;
      case game::kSC_WipeoutHit: a.WipeoutHit(r); break;
      case game::kSC_WipeoutSlideStart: a.WipeoutSlideStart(r); break;
      case game::kSC_WipeoutSlideEnd: a.WipeoutSlideEnd(r); break;
      case game::kSC_WipeoutTumbleStart: a.WipeoutTumbleStart(r); break;
      case game::kSC_WipeoutTumbleEnd: a.WipeoutTumbleEnd(r); break;
      case game::kSC_ResetWipeoutRecoverHit: a.ResetWipeoutRecoverHit(r); break;
      case game::kSC_PlayWipeoutRecoverHit: a.PlayWipeoutRecoverHit(r, c.a); break;
      case game::kSC_PlayWipeoutRecoverFull: a.PlayWipeoutRecoverFull(r); break;
      case game::kSC_Punch: a.Punch(r); break;
      case game::kSC_RiderCollision: a.RiderCollision(r, c.a); break;
      case game::kSC_KnockdownSFX: a.KnockdownSFX(r); break;
      case game::kSC_WallCollision: a.WallCollision(r); break;
      case game::kSC_HandPlantSound: a.HandPlantSound(r); break;
      case game::kSC_PlayerResetEvent: a.PlayerResetEvent(r); break;
      case game::kSC_PlayAniTag: a.PlayAniTag(r, c.b); break;
      case game::kSC_PlayGrunt: a.PlayGrunt(r, c.b, 0); break;
      case game::kSC_PlayBumpGrunt: a.PlayBumpGrunt(r, c.b); break;
      case game::kSC_TurboOn: a.TurboOn(r, c.b != 0); break;
      case game::kSC_TurboOff: a.TurboOff(r); break;
      case game::kSC_TurboDeny: a.TurboDeny(r); break;
      case game::kSC_BoostBar: a.BoostBar(r, c.a, 0.0f); break;
      case game::kSC_Tweak: a.Tweak(r); break;
      case game::kSC_PointsEvent:
        if (countsPoints_) a.PointsEvent(r, c.b);  // the race display doesn't count them either then
        break;
      case game::kSC_MaxPowerEvent: a.MaxPowerEvent(r); break;
      case game::kSC_LoseMaxPowerEvent: a.LoseMaxPowerEvent(r); break;
      case game::kSC_UberRailDeny: a.UberRailDeny(r); break;
      case game::kSC_StartUberSpin: a.StartUberSpin(r); break;
      case game::kSC_EndUberSpin: a.EndUberSpin(r); break;
      case game::kSC_LandedUberTrick: a.LandedUberTrick(r, c.b, static_cast<int>(c.a)); break;
      case game::kSC_SetRailSurface: a.SetRailSurface(c.b); break;
      case game::kSC_Avalanche: a.Avalanche(c.b != 0); break;
      case game::kSC_PlayThunder: a.PlayThunder(0.0f); break;
      case game::kSC_Painted:
        log::Detail("SSX 3: the course asks for mix {}, music {} of kind {}", static_cast<int>(c.id), c.b, static_cast<int>(c.a));
        painted_ = {static_cast<int>(c.a), c.b, static_cast<int>(c.id)};
        break;
      case game::kSC_PlayBoostSpeech: a.PlayBoostSpeech(r, c.b); break;
      case game::kSC_PlayFinishSpeech: a.PlayFinishSpeech(r, c.b); break;
      case game::kSC_PlayCheckpointSpeech: a.PlayCheckpointSpeech(r, c.b); break;
      case game::kSC_LandedMonsterCombo: a.LandedMonsterCombo(r); break;
      case game::kSC_PlayIconSound: a.PlayIconSound(c.b, r, c.a); break;
      case game::kSC_ChangePosition: a.ChangePosition(r, RiderAt(c.with), RiderAt(c.with2), static_cast<int>(c.a), c.b); break;
      case game::kSC_PlayReactionSpeech: a.PlayReactionSpeech(r, c.b); break;
      case game::kSC_PlayWipeoutEndSpeech: a.PlayWipeoutEndSpeech(r); break;
      case game::kSC_PlayBoardPressWipeoutSpeech: a.PlayBoardPressWipeoutSpeech(r); break;
      case game::kSC_PlayBumpSpeech:
        if (game::cSoundRider* by = RiderAt(c.with); by && by != r) a.PlayBumpSpeech(by, r, c.b & 1, c.b >> 1 & 1);
        else a.PlayGrunt(r, game::keCharGruntLength_Short, 1);
        break;
      case game::kSC_WorldSound: a.WorldSound(c.id, At(c), c.b); break;
      case game::kSC_AttachSound: a.AttachSound(c.id, At(c), c.b, 0); break;
      case game::kSC_MoveAttached: a.MoveAttachedSound(c.id, At(c), c.b); break;
      case game::kSC_DetachSound: a.DetachSound(c.id, c.b, 0); break;
      case game::kSC_CollisionSound: {
        const game::cSoundRider* by = RiderAt(c.with) ? RiderAt(c.with) : r;
        a.CollisionSound(by, c.id, c.b, by->isLocalHuman() && c.with2 <= 0);  // with2: who it was, from StepCourse
        break;
      }
      case game::kSC_AttachAudioBank:
        attached_.insert(c.id);
        if (!HearsSection(r->PatchSection, c.id)) a.AttachAudioBank(c.id);
        break;
      case game::kSC_UnAttachAudioBank: a.UnAttachAudioBank(c.id), attached_.erase(c.id); break;
      case game::kSC_Section:
        rider.PatchSection = static_cast<int>(c.id), rider.SectionID = c.b;
        // On the way down the mountain the first rider's section is the place: the sections of courses and lodges have their numbers.
        if (world_->Freeride && c.b >= 0 && c.b < game::kLOCATION_DEBUG) world_->Location = c.b;
        for (const u32 bank : attached_) {
          if (static_cast<int>(game::tResourceID(bank).m_Section) == rider.PatchSection) a.AttachAudioBank(bank);
        }
        break;
    }
    r->Motion = motion;
    r->SurfaceType = surface;
    r->UberState = uber;
    Pass(&c, r);
  }

  bool courseOnly_;
  Library library_;
  std::unique_ptr<game::cSoundWorld> world_;
  std::unique_ptr<game::cSSXAudio> audio_;
  mutable std::shared_ptr<const online::SongPlaying> playing_;
  std::vector<std::vector<RideNoise::Call>> heard_;  // what each of the others did in this step
  std::vector<float> fallSpeed_;                     // cm/s up, of those whom another machine moves
  std::vector<u8> triggers_;                        // the trigger settings, which the game's code reads in place
  i32 numTriggers_ = 0;
  std::set<int> heardThings_;
  std::set<std::tuple<int, u32, int>> heardCalls_;  // for the debug log
  std::set<u32> attached_;  // the sections' banks the world has now, which outlast a race
  int tmp_ = 0;                       // for the debug log
  bool countsPoints_ = true;
  std::vector<std::vector<u8>> areaFiles_;          // the course's, checked, which the areas point into
  std::vector<game::tInstanceAudio> areas_;
  int identity_ = kNobodysVoice, group_ = 0, location_ = -1;
  struct Painted {
    int type, value, mix;
  };
  std::vector<bool> voiced_;              // riders with a voice of their own game's
  std::vector<online::Remark> remarks_;
  bool dj_ = true;  // whether the player wants to hear him
  bool talks_ = false;  // the DJ does
  std::optional<Painted> painted_;  // what the course asks for where this player is, or who is watched for them
  bool watches_ = false;  // somebody else who still rides is watched
  int watched_ = 0;       // whom the music has gone over to, by their number; 0 for this player
  size_t players_ = 1;       // at this window
  bool began_ = false;
  std::vector<bool> done_;   // of the players here, who has finished
  double clock_ = 0.0;
  float ticks_ = 0.0f;
};

}  // namespace

std::vector<SoundingThing> CheckSoundingThings(std::vector<u8>& file, const std::unordered_map<u32, std::array<float, 3>>& stands, i32 triggers) {
  constexpr i32 kMostVolumes = 4;  // the game's TriggerGridAudioNode keeps them in an array of four
  std::vector<SoundingThing> out;
  const Bytes d(file);
  if (!d.Has(0, 0x10) || d.U8(0) != 0) return out;
  const i32 count = d.I32(0xC);
  for (i32 i = 0; i >= 0 && i < count && d.Has(0x10 + static_cast<size_t>(i) * 0x18, 0x18); ++i) {
    const size_t record = 0x10 + static_cast<size_t>(i) * 0x18;
    const u32 id = d.U32(record + 0xC);
    const u32 at = d.U32(record + 0x10);
    if (!stands.contains(id) || at % 4 != 0 || !d.Has(at, 8)) continue;
    const i32 words = d.I32(at), volumes = d.I32(at + 4);
    // What sounds only when it is hit, as most signs do, has no places.
    if (words < 0 || volumes < 0 || (words == 0 && volumes == 0) || !d.Has(at + 8, static_cast<size_t>(words) * 4)) continue;
    if (volumes > kMostVolumes) log::Warn("SSX 3: a thing has {} places that sound; the game hears {}", volumes, kMostVolumes);
    size_t cursor = at + 8 + static_cast<size_t>(words) * 4;
    bool whole = true;
    for (i32 v = 0; v < std::min(volumes, kMostVolumes) && whole; ++v) {
      const i32 type = d.I32(cursor), trigger = d.I32(cursor + 4);
      const size_t size = type == game::kAUDIO_VOLUME_SPHERE ? 0x1C : type == game::kAUDIO_VOLUME_ELLIPSE || type == game::kAUDIO_VOLUME_CONE ? 0x30 : type == game::kAUDIO_VOLUME_AMBIENT ? 0x18 : 0;
      whole = size != 0 && d.Has(cursor, size) && trigger >= 0 && trigger < triggers;
      for (size_t f = 8; whole && f < size; f += 4) whole = std::isfinite(d.F32(cursor + f)) && std::abs(d.F32(cursor + f)) < 1e7f;
      cursor += size;
    }
    if (!whole) continue;
    auto* data = reinterpret_cast<game::tInstanceAudioData*>(file.data() + at);
    data->NumVolumes = std::min(volumes, kMostVolumes);
    out.push_back({id, at});
  }
  return out;
}

std::vector<std::shared_ptr<const audio::Patch>> ReadSoundBank(std::span<const u8> bank) {
  std::vector<std::shared_ptr<const audio::Patch>> out;
  for (BankSound& sound : ReadBank(bank)) out.push_back(std::move(sound.patch));
  return out;
}

namespace {

// The same without the riders, their voices and the songs.
class OnlyCourse final : public online::CourseSounds {
public:
  Sounds sounds{true};
  void Begin(Stage& stage) override { sounds.Begin(stage); }
  void Step(std::span<const online::LifeNoise> noises, std::span<const online::CameraView> ears, Stage& stage) override {
    const RideShow* show = nullptr;
    for (const online::LifeNoise& n : noises) {
      if (n.details && std::string_view(n.details->GameId()) == "ssx3") show = static_cast<const RideShow*>(n.details.get());
    }
    sounds.StepCourse(show, ears, 1.0f / 60.0f, stage);
  }
  void Pause(bool paused, Stage& stage) override { sounds.Pause(paused, stage); }
  void Play(i32 sound, Stage& stage) override { sounds.Play(sound, stage); }
};

}  // namespace

std::unique_ptr<online::CourseSounds> MakeCourseSounds(const std::string& filesDir, const SceneThings& things, std::string* error) {
  auto course = std::make_unique<OnlyCourse>();
  if (!course->sounds.Load(filesDir, {}, {}, &things, error)) return nullptr;
  return course;
}

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, const online::CourseDetails* details,
                                              std::string* error) {
  auto sounds = std::make_unique<Sounds>();
  if (!sounds->Load(filesDir, courseId, characterId, details, error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::ssx3
