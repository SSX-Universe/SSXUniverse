#include "soundlib.h"

#include "sndlib.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <thread>
#include <vector>

namespace ssx::online::ea::snd {
namespace {

using audio::Stage;
using games::common::EaArchive;

constexpr float kFull = 127.0f;
constexpr int kMixRate = 32000;                  // what the game's songs are recorded at
constexpr int kEntryShift = 24;                  // a file of an archive starts at its number times this, in one opened by its header
constexpr u32 kMostOfBank = 4u << 20;            // the largest of the game's has 0.6 MB
constexpr u32 kMostOfPiece = 2u << 20;           // of a song or of what is said: a second or a few
constexpr int kMargin = 256;                     // zeroes after a file: the speech library looks a little ahead

std::string Lower(std::string_view s) {
  std::string out(s);
  std::transform(out.begin(), out.end(), out.begin(), [](char c) { return c == '\\' ? '/' : static_cast<char>(std::tolower(static_cast<unsigned char>(c))); });
  return out;
}
std::string OnDisk(std::string_view name) {
  std::string out = Lower(name);
  std::transform(out.begin(), out.end(), out.begin(), [](char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); });
  return out;
}

// ---- Banks

struct BankSound {
  std::shared_ptr<const audio::Patch> patch;
  struct Keys {
    int keyMin = 0, keyMax = 127, velocityMin = 0, velocityMax = 127;
    float bendCents = 0.0f, releaseSeconds = -1.0f;
  };
  std::vector<Keys> keys;
  bool AllKeys() const {
    return std::all_of(keys.begin(), keys.end(), [](const Keys& k) { return k.keyMin <= 0 && k.keyMax >= 127 && k.velocityMin <= 0 && k.velocityMax >= 127; });
  }
};
struct Bank {
  std::string file;
  std::vector<BankSound> sounds;
  std::atomic<int> ready = 0;  // 1 once it is there, -1 if it can't be read
};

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

void ReadBank(std::span<const u8> bytes, std::vector<BankSound>& sounds) {
  const u32 count = bytes.size() >= 8 ? u32{bytes[6]} | u32{bytes[7]} << 8 : 0;
  sounds.resize(count);
  for (u32 i = 0; i < count; ++i) {
    games::common::EaPatch patch;
    std::string error;
    if (!games::common::ReadEaBankPatch(bytes, i, patch, &error) || patch.layers.empty()) continue;  // the lists have gaps
    for (const games::common::EaLayer& l : patch.layers) {
      sounds[i].keys.push_back({l.keyMin, l.keyMax, l.velocityMin, l.velocityMax, l.bendCents, l.releaseSeconds});
    }
    sounds[i].patch = ToPatch(std::move(patch));
  }
}

// ---- Streams: files that play one after another without a gap

struct Piece {
  std::vector<std::vector<i16>> channels;
  int rate = 0;
  float volume = 1.0f;
  std::atomic<int> ready = 0;
  size_t Frames() const { return ready > 0 && !channels.empty() ? channels[0].size() : 0; }
  int Ms(double frames) const { return rate > 0 ? static_cast<int>(frames * 1000.0 / rate) : 0; }
};
struct Request {
  int id = 0;
  int hold = 0;  // below 0 until it is let go
  std::shared_ptr<Piece> piece;
  double at = 0.0;  // frames that were played
};
struct Channel {
  bool voice = false;  // what is said, played on the stage; the rest is music's, in the mixer
  std::deque<Request> requests;
  float volume = kFull, to = kFull, by = 0.0f;  // of 127; by: each hundredth of a second
  int pitch = 0x1000, azimuth = 0;
  float gain = -1.0f;  // as it was last mixed
  Stage::Id saying = 0;
};

// The songs and what surrounds the start, for the stage's one piece of music. The audio thread reads it.
class Mixer final : public audio::Stream {
public:
  // The audio thread takes it with the stage's own lock held (Read), so nobody may call the stage while they hold this one:
  // the two would wait for each other forever. What is said needs none, but to come and go: the audio thread leaves it alone.
  std::mutex lock;
  std::condition_variable decoded;
  std::map<int, Channel> channels;
  float master = 1.0f;
  bool paused = false;

  int Rate() const override { return kMixRate; }
  void Read(float* out, int frames, bool waits) override {
    std::fill_n(out, static_cast<size_t>(std::max(frames, 0)) * 2, 0.0f);
    std::unique_lock<std::mutex> guard(lock);
    if (paused) return;
    for (auto& [id, c] : channels) {
      if (!c.voice && c.pitch > 0) Mix(c, out, frames, waits, guard);
    }
  }

private:
  void Mix(Channel& c, float* out, int frames, bool waits, std::unique_lock<std::mutex>& guard) {
    const float target = c.volume / kFull * master;
    if (c.gain < 0.0f) c.gain = target;
    const float slide = (target - c.gain) / static_cast<float>(std::max(frames, 1));
    int done = 0;
    while (done < frames && !c.requests.empty() && c.requests.front().hold >= 0) {
      Request& r = c.requests.front();
      const std::shared_ptr<Piece> piece = r.piece;
      if (waits && piece->ready == 0) decoded.wait_for(guard, std::chrono::seconds(2), [&] { return piece->ready != 0; });
      if (piece->ready == 0) break;
      const double step = static_cast<double>(piece->rate) / kMixRate * c.pitch / 4096.0;
      const size_t have = piece->Frames();
      if (piece->ready > 0 && step > 0.0) {
        const std::vector<i16>& left = piece->channels[0];
        const std::vector<i16>& right = piece->channels[piece->channels.size() > 1 ? 1 : 0];
        const bool one = piece->channels.size() == 1;
        const float turn = one ? std::sin(static_cast<float>(c.azimuth & 0xFFFF) / 65536.0f * 6.2831853f) : 0.0f;
        const float toLeft = piece->volume * std::sqrt(std::max(0.0f, 1.0f - turn)), toRight = piece->volume * std::sqrt(std::max(0.0f, 1.0f + turn));
        for (; done < frames && r.at < static_cast<double>(have); ++done, r.at += step) {
          const size_t i = static_cast<size_t>(r.at), j = std::min(i + 1, have - 1);
          const float part = static_cast<float>(r.at - static_cast<double>(i)), gain = c.gain + slide * static_cast<float>(done);
          out[done * 2] += (static_cast<float>(left[i]) * (1.0f - part) + static_cast<float>(left[j]) * part) * toLeft * gain;
          out[done * 2 + 1] += (static_cast<float>(right[i]) * (1.0f - part) + static_cast<float>(right[j]) * part) * toRight * gain;
        }
      }
      if (piece->ready > 0 && step > 0.0 && r.at < static_cast<double>(have)) break;
      const double over = piece->ready > 0 ? std::max(0.0, r.at - static_cast<double>(have)) : 0.0;
      c.requests.pop_front();
      if (!c.requests.empty()) c.requests.front().at = over;
    }
    c.gain = target;
  }
};

// The sound files, for one thread.
struct Files {
  const std::string filesDir;
  const char* const game;  // its name
  EaArchive archives[3];
  std::map<std::string, EaArchive> others;  // of a course's own, by their paths
  std::set<std::string> unreadable;         // said once
  std::map<const EaArchive::File*, std::vector<u8>> atHand;  // ReadAhead's

  // The small files that a race asks for all at once as it begins: where each thing that is said is, what the crowd does and
  // the songs' maps. SSX (2000) has over a hundred, all over its largest archive, and a hard disk took more than a second
  // over them in the race's first picture. All of them together take less than half a megabyte.
  void ReadAhead() {
    constexpr u32 kSmall = 256u << 10;
    for (EaArchive& a : archives) {
      if (!a.IsOpen()) continue;
      std::vector<const EaArchive::File*> wanted;
      for (const EaArchive::File& f : a.Files()) {
        const std::string name = Lower(f.path);
        const auto ends = [&](std::string_view with) { return name.ends_with(with); };
        if (f.size <= kSmall && (ends(".hdr") || ends("event.dat") || ends("headers.big") || ends(".eam") || ends(".mpf"))) wanted.push_back(&f);
      }
      std::sort(wanted.begin(), wanted.end(), [](const EaArchive::File* x, const EaArchive::File* y) { return x->offset < y->offset; });  // as they lie on the disk
      std::vector<u8> bytes;
      for (const EaArchive::File* f : wanted) {
        if (a.Read(*f, bytes)) atHand.emplace(f, bytes);
      }
    }
  }

  EaArchive* Whole(const std::string& path) {
    const auto [it, added] = others.try_emplace(path);
    if (added) (void)it->second.Open(platform::JoinPath(filesDir, path));
    return it->second.IsOpen() ? &it->second : nullptr;
  }
  const EaArchive::File* FindFile(const std::string& name, EaArchive*& in) {
    if (name.empty() || name[0] != '|') return nullptr;
    const std::string path = Lower(std::string_view(name).substr(1));
    for (EaArchive& a : archives) {
      if (const EaArchive::File* f = a.IsOpen() ? a.Find(path) : nullptr) return in = &a, f;
    }
    return nullptr;
  }
  bool ReadWhole(const std::string& name, u32 most, std::vector<u8>& out) {
    EaArchive* in = nullptr;
    const EaArchive::File* f = FindFile(name, in);
    if (const auto read = atHand.find(f); f && read != atHand.end() && read->second.size() <= most) return out = read->second, true;
    const bool ok = f ? f->size <= most && in->Read(*f, out) : name.empty() || name[0] == '|' ? false : platform::ReadFile(platform::JoinPath(filesDir, OnDisk(name)), out);
    if ((!ok || out.size() > most) && unreadable.insert(name).second) log::Warn("{}: the sound file {} can't be read", game, name);
    return ok && out.size() <= most;
  }
  // From a place in a file on, no more than a piece has.
  bool ReadPart(const std::string& name, int offset, std::vector<u8>& out) {
    if (offset < 0) return false;
    EaArchive* in = nullptr;
    const EaArchive::File* f = nullptr;
    u32 at = static_cast<u32>(offset);
    if (!name.empty() && name[0] == '|') {
      f = FindFile(name, in);
    } else if ((in = Whole(OnDisk(name))) != nullptr) {
      const size_t number = at >> kEntryShift;
      at &= (1u << kEntryShift) - 1;
      f = number < in->Files().size() ? &in->Files()[number] : nullptr;
    }
    if (!f || at >= f->size) return false;
    out.resize(std::min(f->size - at, kMostOfPiece));
    return in->ReadAt(*f, at, out.data(), out.size());
  }
};

struct Block {
  size_t size = 0;
  std::vector<games::common::BigMember> members;  // if it is an archive
  std::vector<EaArchive::File> files;             // of the archive that this is only the header of
};

}  // namespace

struct SoundLibrary::Inside {
  Inside(std::string dir, const Game& g) : filesDir(std::move(dir)), game(g), files{filesDir, g.name}, meanwhile{filesDir, g.name} {}
  ~Inside() {
    {
      std::lock_guard<std::mutex> guard(workLock);
      ends = true;
    }
    more.notify_all();
    if (worker.joinable()) worker.join();
    for (auto& [at, b] : blocks) delete[] static_cast<char*>(const_cast<void*>(at));
  }

  const std::string filesDir;
  const Game game;
  Stage* stage = nullptr;
  double clock = 0.0, ticked = 0.0;
  float master = 1.0f;
  std::vector<void (*)()> clients;
  struct Task {
    int (*run)();
    int every, next;
  };
  std::vector<Task> tasks;
  int tick = 0;
  std::mt19937 chance{std::random_device{}()};

  // What is read meanwhile has archives of its own (an archive is for one thread at a time), so that the game's thread never
  // waits for a slow disk to be done with somebody else's.
  Files files, meanwhile;
  std::map<const void*, Block> blocks;  // what the game was given, for it to give back

  char* Keep(size_t size, Block** block = nullptr) {
    char* at = new char[size + kMargin]();
    Block& b = blocks[at];
    b.size = size;
    if (block) *block = &b;
    return at;
  }

  // ---- What is read meanwhile
  std::mutex workLock;
  std::condition_variable more;
  std::deque<std::function<void()>> work;
  bool ends = false;
  std::thread worker;
  void Later(std::function<void()> what) {
    {
      std::lock_guard<std::mutex> guard(workLock);
      work.push_back(std::move(what));
    }
    if (!worker.joinable()) worker = std::thread([this] { Work(); });
    more.notify_one();
  }
  void Work() {
    while (true) {
      std::function<void()> next;
      {
        std::unique_lock<std::mutex> guard(workLock);
        more.wait(guard, [&] { return ends || !work.empty(); });
        if (ends) return;
        next = std::move(work.front());
        work.pop_front();
      }
      next();
    }
  }

  // ---- Banks and their sounds
  std::map<int, std::shared_ptr<Bank>> banks;
  std::map<int, int> fills;  // the bank that stands in where another has nothing (SNDbankfillfrom)
  std::map<std::string, std::weak_ptr<Bank>> known;
  struct Sound {
    std::shared_ptr<const audio::Patch> patch;  // until it plays
    Stage::Id id = 0;
    int bank = 0;
    bool changed = false;
    float volume = kFull, to = kFull, by = 0.0f;  // of 127; by: each hundredth of a second
    bool stops = false;                           // once it is there
    float stop = -1.0f;                           // seconds to fade away in, or less than 0
    int pitch = 0x1000, azimuth = 0, bend = 64;
    float keyPitch = 1.0f, loudness = 1.0f, bendCents = 0.0f, releaseSeconds = -1.0f;
    double ends = -1.0;  // by the clock; below 0 for one that goes on
  };
  std::map<int, Sound> sounds;
  int next = 1;
  std::set<std::pair<std::string, int>> missing;

  Sound* Find(int handle) {
    const auto it = sounds.find(handle);
    return it == sounds.end() || it->second.stop >= 0.0f ? nullptr : &it->second;
  }
  Stage::Playing Now(const Sound& s) const {
    const float bend = static_cast<float>(s.bend - 64) * s.bendCents / 64.0f;  // iSNDcalcpitch
    return {.volume = std::clamp(s.volume / kFull, 0.0f, 1.0f) * s.loudness * master, .pitch = static_cast<float>(s.pitch) / 4096.0f * s.keyPitch * std::exp2(bend / 1200.0f), .azimuth = Turn(s.azimuth)};
  }
  static float Turn(int azimuth) { return static_cast<float>(azimuth & 0xFFFF) / 65536.0f * 6.2831853f; }

  // ---- Streams
  std::shared_ptr<Mixer> mixer = std::make_shared<Mixer>();
  bool mixes = false;

  void Tick() {
    ++tick;
    for (auto& [handle, s] : sounds) {
      if (s.by == 0.0f || s.stop >= 0.0f) continue;
      s.volume += s.by;
      if ((s.by > 0.0f) == (s.volume >= s.to)) {
        s.volume = s.to, s.by = 0.0f;
        if (s.stops) s.stop = 0.0f;
      }
      s.changed = true;
    }
    {
      std::lock_guard<std::mutex> guard(mixer->lock);
      for (auto& [id, c] : mixer->channels) {
        if (c.saying && !c.requests.empty()) c.requests.front().at += c.requests.front().piece->rate * 0.01 * c.pitch / 4096.0;  // on the stage
        if (c.by == 0.0f) continue;
        c.volume += c.by;
        if ((c.by > 0.0f) == (c.volume >= c.to)) c.volume = c.to, c.by = 0.0f;
      }
    }
    const std::vector<void (*)()> now = clients;  // one may take itself off
    for (void (*client)() : now) client();
    for (size_t i = 0; i < tasks.size(); ++i) {
      if (tick < tasks[i].next) continue;
      tasks[i].next = tick + std::max(tasks[i].every, 1);
      tasks[i].run();
    }
  }
  // What is said: a piece at a time, on the stage. Never with the mixer's lock held.
  void Say(Channel& c) {
    if (c.saying && !stage->Plays(c.saying)) {
      c.saying = 0;
      if (!c.requests.empty()) c.requests.pop_front();
    }
    const auto how = [&] { return Stage::Playing{.volume = std::clamp(c.volume / kFull, 0.0f, 1.0f) * master, .pitch = static_cast<float>(c.pitch) / 4096.0f, .azimuth = Turn(c.azimuth), .group = Stage::Group::Voice}; };
    while (!c.saying && !c.requests.empty() && c.requests.front().hold >= 0 && c.requests.front().piece->ready != 0) {
      Piece& piece = *c.requests.front().piece;
      if (piece.ready < 0) {
        c.requests.pop_front();
        continue;
      }
      auto wave = std::make_shared<audio::Wave>();
      wave->rate = piece.rate;
      wave->channels = piece.channels;
      auto patch = std::make_shared<audio::Patch>();
      audio::Layer& layer = patch->layers.emplace_back();
      layer.wave = std::move(wave);
      layer.volume = piece.volume;
      c.saying = stage->Play(std::move(patch), how());
      if (!c.saying) c.requests.pop_front();
      return;
    }
    if (c.saying) {
      const Stage::Playing now = how();
      stage->Change(c.saying, now.volume, now.pitch, now.azimuth);
    }
  }
  void Flush() {
    for (auto it = sounds.begin(); it != sounds.end();) {
      Sound& s = it->second;
      if (s.patch) {
        s.id = s.stop >= 0.0f ? 0 : stage->Play(s.patch, Now(s));
        s.patch = nullptr;
      } else if (s.changed) {
        const Stage::Playing now = Now(s);
        stage->Change(s.id, now.volume, now.pitch, now.azimuth);
      }
      s.changed = false;
      if (s.stop >= 0.0f) {
        if (s.id) stage->Stop(s.id, s.stop);
        it = sounds.erase(it);
      } else {
        it = stage->Plays(s.id) ? std::next(it) : sounds.erase(it);
      }
    }
    for (auto& [id, c] : mixer->channels) {
      if (c.voice) Say(c);
    }
    bool songs = false;
    {
      std::lock_guard<std::mutex> guard(mixer->lock);
      mixer->master = master;
      songs = std::any_of(mixer->channels.begin(), mixer->channels.end(), [](const auto& c) { return !c.second.voice && !c.second.requests.empty(); });
    }
    // Not for voices alone: the songs are another game's then.
    if (!mixes && songs)
       stage->SetMusic(mixer, 1.0f), mixes = true;
  }
};

SoundLibrary* SoundLibrary::Now = nullptr;

SoundLibrary::SoundLibrary(std::string filesDir, const Game& game) : in_(std::make_unique<Inside>(std::move(filesDir), game)) {}
SoundLibrary::~SoundLibrary() {
  if (Now == this) Now = nullptr;
}
bool SoundLibrary::Open(std::string* error) {
  for (size_t i = 0; i < std::size(in_->game.archives); ++i) {
    std::string why;
    const std::string path = platform::JoinPath(in_->filesDir, in_->game.archives[i]);
    if (!in_->files.archives[i].Open(path, &why) || !in_->meanwhile.archives[i].Open(path, &why)) {
      if (i == 0) {
        if (error) *error = why;
        return false;
      }
      log::Warn("{}: {}", in_->game.name, why);
    }
  }
  // The game reads its lists, a song's map and what the courses' own archives have as the race begins, which a slow disk
  // would hold up: now they are at hand. The banks are in AUDIO.BIG.
  in_->files.ReadAhead();
  constexpr u64 kSmall = 32u << 20;  // AUDIO.BIG has up to 18 MB
  std::vector<u8> bytes;
  for (const char* folder : {"DATA/CONFIG", "DATA/AUDIO"}) {
    for (const platform::DirectoryEntry& e : platform::ListDirectory(platform::JoinPath(in_->filesDir, folder))) {
      const std::string name = OnDisk(std::string(folder) + "/" + e.name);
      const bool archive = name.ends_with(".BIG");
      if (e.isDirectory || e.size > kSmall || (!archive && !name.ends_with(".INF"))) continue;
      if (archive && !name.ends_with("/AUDIO.BIG")) (void)in_->files.Whole(name), (void)in_->meanwhile.Whole(name);
      else (void)platform::ReadFile(platform::JoinPath(in_->filesDir, name), bytes);
    }
  }
  return true;
}
void SoundLibrary::Reach(Stage& stage) {
  if (in_->stage != &stage) in_->mixes = false;
  in_->stage = &stage;
}
void SoundLibrary::Advance(float seconds) {
  in_->clock += seconds;
  for (; in_->ticked + 0.01 <= in_->clock + 1e-6; in_->ticked += 0.01) in_->Tick();
}
void SoundLibrary::Flush() { in_->Flush(); }
void SoundLibrary::Silence() {
  Inside& in = *in_;
  if (in.stage) {
    // Only its own: another game's sounds can be on the stage as well.
    for (const auto& [handle, s] : in.sounds) in.stage->Stop(s.id, 0.02f);
    for (auto& [id, c] : in.mixer->channels) in.stage->Stop(std::exchange(c.saying, 0), 0.02f);
    if (in.mixes) in.stage->SetMusic(nullptr, 0.0f);
  }
  in.mixes = false;
  in.sounds.clear();
}

namespace {
SoundLibrary::Inside& L() { return SoundLibrary::Now->in(); }
}  // namespace

// ---- Memory and files

void* _MEM_allocz(const char*, int size, int) { return L().Keep(static_cast<size_t>(std::max(size, 0))); }
void* REAL__MEM_alloc(const char*, int size, int) { return L().Keep(static_cast<size_t>(std::max(size, 0))); }
void REAL__MEM_free(void* block) {
  if (block && L().blocks.erase(block)) delete[] static_cast<char*>(block);
}
int FILE_exists(const char* name) {
  EaArchive* in = nullptr;
  if (name && name[0] == '|') return L().files.FindFile(name, in) != nullptr;
  const std::string path = platform::JoinPath(L().filesDir, OnDisk(name ? name : ""));
  std::vector<u8> bytes;
  return L().files.Whole(OnDisk(name ? name : "")) != nullptr || platform::ReadFile(path, bytes);
}
int FILE_size(const char* name) {
  std::vector<u8> bytes;
  return L().files.ReadWhole(name ? name : "", kMostOfBank, bytes) ? static_cast<int>(bytes.size()) : 0;
}
int FILE_loadat(const char* name, void* address, int maxsize) {
  std::vector<u8> bytes;
  if (maxsize < 0 || !L().files.ReadWhole(name ? name : "", static_cast<u32>(maxsize), bytes)) return 0;
  std::copy(bytes.begin(), bytes.end(), static_cast<u8*>(address));
  return static_cast<int>(bytes.size());
}
char* FILE_loadz(const char* name, int) {
  std::vector<u8> bytes;
  if (!L().files.ReadWhole(name ? name : "", kMostOfBank, bytes)) return nullptr;
  Block* block = nullptr;
  char* at = L().Keep(bytes.size(), &block);
  std::copy(bytes.begin(), bytes.end(), at);
  games::common::ReadBigArchive(bytes, block->members);
  std::erase_if(block->members, [&](const games::common::BigMember& m) { return m.compressed || u64{m.offset} + m.size > bytes.size(); });
  return at;
}
void* FILE_loadbigheader(const char* name, int) {
  EaArchive* in = L().files.Whole(OnDisk(name ? name : ""));
  if (!in) return nullptr;
  Block* block = nullptr;
  char* at = L().Keep(16, &block);
  block->files = in->Files();
  return at;
}
int FILE_datasize(const void* data) {
  if (!data) return 0;
  auto it = L().blocks.upper_bound(data);
  if (it == L().blocks.begin()) return 0;
  --it;
  const size_t into = static_cast<size_t>(static_cast<const char*>(data) - static_cast<const char*>(it->first));
  return into <= it->second.size + kMargin ? static_cast<int>(it->second.size + kMargin - into) : 0;
}
namespace {
const Block* Archive(const void* at) {
  const auto it = L().blocks.find(at);
  return it == L().blocks.end() ? nullptr : &it->second;
}
}  // namespace
int BIG_count(const void* archive) {
  const Block* b = Archive(archive);
  return b ? static_cast<int>(std::max(b->members.size(), b->files.size())) : 0;
}
// ONLINE: never out of range, for a name or a number that isn't there it is a place past the end.
int BIG_locateentry(const void* header, const char* name, int index, int* offset, int* size) {
  const Block* b = Archive(header);
  size_t i = b ? b->files.size() : 0;
  if (b && name) {
    for (i = 0; i < b->files.size() && Lower(b->files[i].path) != Lower(name); ++i) {}
  } else if (b && index >= 0) {
    i = std::min(static_cast<size_t>(index), i);
  }
  const bool found = b && i < b->files.size() && i < 127;
  *offset = found ? static_cast<int>(i << kEntryShift) : 127 << kEntryShift;
  if (size) *size = found ? static_cast<int>(b->files[i].size) : 0;
  return found;
}
const char* BIG_locateentryz(const void* archive, const char* name, int index, int* offset, int* size) {
  const Block* b = Archive(archive);
  if (!b) return nullptr;
  for (size_t i = 0; i < b->members.size(); ++i) {
    const games::common::BigMember& m = b->members[i];
    if (name ? Lower(m.path) != Lower(name) : static_cast<int>(i) != index) continue;
    if (offset) *offset = static_cast<int>(m.offset);
    if (size) *size = static_cast<int>(m.size);
    return m.path.c_str();
  }
  return nullptr;
}
char* BIG_locatez(const void* archive, const char* name) {
  int offset = 0;
  return BIG_locateentryz(archive, name, 0, &offset, nullptr) ? const_cast<char*>(static_cast<const char*>(archive)) + offset : nullptr;
}

// ---- Time

int TIMER_gettick(void) { return L().tick; }
void SYNCTASK_add(int (*func)(void), int interval, int delay) { L().tasks.push_back({func, interval, L().tick + delay}); }
void SYNCTASK_del(int (*func)(void)) { std::erase_if(L().tasks, [&](const auto& t) { return t.run == func; }); }
void SNDSYS_add100hzclient(void (*callback)(void)) { L().clients.push_back(callback); }
void SNDSYS_remove100hzclient(void (*callback)(void)) { std::erase(L().clients, callback); }
unsigned int BXrand() { return static_cast<unsigned int>(L().chance()); }

// ---- Banks

int SNDmastervol(int volume) {
  L().master = static_cast<float>(std::clamp(volume, 0, 127)) / kFull;
  for (auto& [handle, s] : L().sounds) s.changed = true;
  return 0;
}
int SNDbankload(const char* name) {
  SoundLibrary::Inside& in = L();
  std::shared_ptr<Bank> bank = in.known[name].lock();
  if (!bank) {
    bank = std::make_shared<Bank>();
    bank->file = name;
    in.known[name] = bank;
    in.Later([&in, bank, path = std::string(name)] {
      std::vector<u8> bytes;
      const bool read = in.meanwhile.ReadWhole(path, kMostOfBank, bytes);
      if (read) ReadBank(bytes, bank->sounds);
      bank->ready = read ? 1 : -1;
    });
  }
  in.banks[in.next] = std::move(bank);
  return in.next++;
}
void SNDbankfillfrom(int bank, const char* from) {
  if (L().banks.contains(bank) && !L().fills.contains(bank)) L().fills[bank] = SNDbankload(from);
}
int SNDbankready(int bank) {
  const auto it = L().banks.find(bank);
  return it == L().banks.end() ? -1 : it->second->ready.load();
}
int SNDbankremove(int bank) {
  for (auto& [handle, s] : L().sounds) {
    if (s.bank == bank) s.stop = 0.0f;
  }
  L().banks.erase(bank);
  if (const auto fill = L().fills.find(bank); fill != L().fills.end()) {
    const int with = fill->second;
    L().fills.erase(fill);
    L().banks.erase(with);
  }
  return 0;
}
int SNDbankinuse(int bank) {
  return std::any_of(L().sounds.begin(), L().sounds.end(), [&](const auto& s) { return s.second.bank == bank && s.second.stop < 0.0f; }) ? 1 : 0;
}
namespace {
const BankSound* PatchIn(int bank, int patch) {
  const auto it = L().banks.find(bank);
  if (it == L().banks.end() || it->second->ready <= 0 || patch < 0 || static_cast<size_t>(patch) >= it->second->sounds.size()) return nullptr;
  const BankSound& s = it->second->sounds[static_cast<size_t>(patch)];
  return s.patch ? &s : nullptr;
}
const BankSound* PatchOf(int bank, int patch) {
  if (const BankSound* s = PatchIn(bank, patch)) return s;
  const auto fill = L().fills.find(bank);
  return fill == L().fills.end() ? nullptr : PatchIn(fill->second, patch);
}
}  // namespace
// Why a sound isn't there, for the log.
static std::string WhyNot(int bank, int patch) {
  const auto it = L().banks.find(bank);
  if (it == L().banks.end()) return "no such bank";
  const Bank& b = *it->second;
  const std::string_view name = std::string_view(b.file).substr(b.file.find_last_of("/\\") + 1);
  if (const int ready = b.ready; ready <= 0) return std::format("{} {}", name, ready == 0 ? "is still being read" : "can't be read");
  if (patch < 0 || static_cast<size_t>(patch) >= b.sounds.size()) return std::format("{} has {}", name, b.sounds.size());
  return std::format("{} has none in that place", name);
}
int SNDBANK_patchinfo(int bank, int patch, void* format, void*, unsigned int* samples) {
  const BankSound* s = PatchOf(bank, patch);
  if (!s) return SNDERR_BADPARAM;
  const audio::Wave& wave = *s->patch->layers[0].wave;
  *static_cast<unsigned short*>(format) = static_cast<unsigned short>(std::clamp(wave.rate, 1, 65535));
  *samples = wave.channels.empty() ? 0 : static_cast<unsigned int>(wave.channels[0].size());
  return 0;
}
// SNDBANKI_playpatch: the layers that take the key and velocity, at the key's pitch and as loud as the velocity.
int SNDBANK_play(int bank, int patch, SNDPLAYOPTS* opts) {
  const BankSound* sound = PatchOf(bank, patch);
  if (!sound) {
    if (bank >= 0 && L().missing.insert({std::to_string(bank), patch}).second) {
      // The games ask for sounds that their own banks have an empty place for, too.
      const auto it = L().banks.find(bank);
      const bool leftOut = it != L().banks.end() && it->second->ready > 0 && patch >= 0 && static_cast<size_t>(patch) < it->second->sounds.size();
      const std::string why = std::format("{}: sound {} of bank {} isn't there: {}", L().game.name, patch, bank, WhyNot(bank, patch));
      if (leftOut) log::Detail("{}", why);
      else log::Debug("{}", why);
    }
    return -1;
  }
  const int key = std::clamp<int>(opts->keynum, 0, 127), velocity = std::clamp<int>(opts->velocity, 0, 127);
  std::shared_ptr<const audio::Patch> played = sound->patch;
  if (!sound->AllKeys()) {
    auto some = std::make_shared<audio::Patch>();
    some->randomCents = sound->patch->randomCents;
    for (size_t i = 0; i < sound->keys.size() && i < sound->patch->layers.size(); ++i) {
      const BankSound::Keys& k = sound->keys[i];
      if (key >= k.keyMin && key <= k.keyMax && velocity >= k.velocityMin && velocity <= k.velocityMax) some->layers.push_back(sound->patch->layers[i]);
    }
    if (some->layers.empty()) return -1;
    played = std::move(some);
  }
  SoundLibrary::Inside::Sound s;
  s.bank = bank;
  s.volume = s.to = opts->vol;
  s.pitch = opts->pitchmult, s.azimuth = opts->azimuth, s.bend = std::clamp<int>(opts->bend, 0, 127);
  for (const BankSound::Keys& k : sound->keys) s.bendCents = std::max(s.bendCents, k.bendCents), s.releaseSeconds = std::max(s.releaseSeconds, k.releaseSeconds);
  s.keyPitch = std::exp2(static_cast<float>(key - 60) / 12.0f);
  s.loudness = static_cast<float>(velocity) / kFull;
  double longest = 0.0;
  bool loops = false;
  for (const audio::Layer& l : played->layers) {
    loops |= l.wave->loops;
    if (!l.wave->channels.empty() && l.wave->rate > 0) longest = std::max(longest, static_cast<double>(l.wave->channels[0].size()) / l.wave->rate);
  }
  s.ends = loops || s.pitch <= 0 ? -1.0 : L().clock + longest / (s.pitch / 4096.0 * s.keyPitch);
  s.patch = std::move(played);
  const int handle = L().next++;
  L().sounds[handle] = std::move(s);
  return handle;
}

int SNDover(int handle) {
  const auto* s = L().Find(handle);
  return !s || (!s->patch && !L().stage->Plays(s->id)) ? 1 : 0;
}
int SNDstop(int handle) {
  if (auto* s = L().Find(handle)) s->stop = 0.02f;
  return 0;
}
int SNDrelease(int handle) {
  if (auto* s = L().Find(handle)) s->stop = std::max(s->releaseSeconds, 0.02f);
  return 0;
}
int SNDvol(int handle, int volume) {
  if (auto* s = L().Find(handle)) s->volume = s->to = static_cast<float>(std::clamp(volume, 0, 127)), s->by = 0.0f, s->changed = true;
  return 0;
}
int SNDautovol(int handle, int fadetime, int volume) {
  if (auto* s = L().Find(handle)) {
    if (volume < 0) return s->stop = std::max(static_cast<float>(fadetime) / 100.0f, 0.02f), 0;
    if (fadetime <= 0) return SNDvol(handle, volume);
    s->to = static_cast<float>(std::min(volume, 127));
    s->by = (s->to - s->volume) / static_cast<float>(fadetime);
  }
  return 0;
}
int SND3dpos(int handle, int azimuth, int) {
  if (auto* s = L().Find(handle)) s->azimuth = azimuth, s->changed = true;
  return 0;
}
int SNDpitchmult(int handle, int pitch) {
  if (auto* s = L().Find(handle)) s->pitch = std::clamp(pitch, 0, 0xFFFF), s->changed = true;
  return 0;
}
int SNDpitchbend(int handle, int bend) {
  if (auto* s = L().Find(handle)) s->bend = std::clamp(bend, 0, 127), s->changed = true;
  return 0;
}
int SNDtimeremaining(int handle) {
  const auto* s = L().Find(handle);
  return !s ? 0 : s->ends < 0.0 ? 0x7FFFFFF : static_cast<int>(std::max(0.0, s->ends - L().clock) * 100.0);
}
int SNDplaysetdef(SNDPLAYOPTS* opts) {
  *opts = {};
  opts->vol = 127, opts->bend = 64, opts->keynum = 60, opts->velocity = 127;
  opts->pitchmult = opts->timemult = opts->tempomult = 0x1000;
  return 0;
}

// ---- Streams

namespace {
Channel* ChannelOf(int stream) {
  const auto it = L().mixer->channels.find(stream);
  return it == L().mixer->channels.end() ? nullptr : &it->second;
}
Request* RequestOf(int request, Channel** in = nullptr) {
  for (auto& [id, c] : L().mixer->channels) {
    for (Request& r : c.requests) {
      if (r.id == request) {
        if (in) *in = &c;
        return &r;
      }
    }
  }
  return nullptr;
}
// What it is saying stops. Before the mixer's lock is taken.
void Hush(int stream) {
  Channel* const c = ChannelOf(stream);
  if (c && c->saying) L().stage->Stop(std::exchange(c->saying, 0), 0.02f);
}
}  // namespace

int SNDSTRM_create(SNDPLAYOPTS* opts, int, int, void*, int) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  Channel& c = L().mixer->channels[L().next];
  c.volume = c.to = opts->vol;
  c.pitch = opts->pitchmult, c.azimuth = opts->azimuth;
  return L().next++;
}
int SNDSTRM_destroy(int stream) {
  Hush(stream);
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  L().mixer->channels.erase(stream);
  return 0;
}
int SNDSTRM_queuefile(int stream, int holdtime, const char* name, int offset) {
  SoundLibrary::Inside& in = L();
  std::lock_guard<std::mutex> guard(in.mixer->lock);
  Channel* c = ChannelOf(stream);
  if (!c || !name) return SNDERR_BADPARAM;
  if (c->requests.size() >= 32) return SNDERR_QUEUEFULL;  // the game never has more than 8
  c->voice = Lower(name).find("speech") != std::string::npos;
  Request& r = c->requests.emplace_back();
  r.id = in.next++;
  r.hold = holdtime;
  r.piece = std::make_shared<Piece>();
  if (c->voice) log::Detail("{}: says {} at {}", in.game.name, name, offset);
  in.Later([&in, piece = r.piece, mixer = in.mixer, path = std::string(name), offset] {
    std::vector<u8> bytes;
    games::common::EaSound sound;
    size_t at = 0;
    std::string why = "it isn't there";
    const bool read = in.meanwhile.ReadPart(path, offset, bytes) && games::common::ReadEaStream(bytes, at, sound, &why) && sound.rate > 0 && !sound.channels.empty();
    if (!read) log::Debug("{}: nothing to play in {} at {}: {}", in.game.name, path, offset, why);
    {
      std::lock_guard<std::mutex> held(mixer->lock);
      piece->rate = sound.rate, piece->volume = sound.volume;
      piece->channels = std::move(sound.channels);
      piece->ready = read ? 1 : -1;
    }
    mixer->decoded.notify_all();
  });
  return r.id;
}
int SNDSTRM_replacefile(int stream, int holdtime, const char* name, int offset) {
  SNDSTRM_purge(stream);
  return SNDSTRM_queuefile(stream, holdtime, name, offset);
}
int SNDSTRM_modifyhold(int request, int holdtime) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  Request* r = RequestOf(request);
  if (!r) return SNDERR_BADPARAM;
  r->hold = holdtime;
  return 0;
}
int SNDSTRM_purge(int stream) {
  Hush(stream);
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  if (Channel* c = ChannelOf(stream)) c->requests.clear();
  return 0;
}
int SNDSTRM_status(int stream, SNDSTREAMSTATUS* status) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  *status = {0, -1, 0};
  const Channel* c = ChannelOf(stream);
  if (!c) return SNDERR_BADPARAM;
  status->outstandingrequests = static_cast<int>(c->requests.size());
  if (!c->requests.empty()) status->currentrequest = c->requests.front().id;
  for (const Request& r : c->requests) status->timebuffered += std::max(0, r.piece->Ms(static_cast<double>(r.piece->Frames()) - r.at));
  return 0;
}
int SNDSTRM_requeststatus(int request, SNDREQUESTSTATUS* status) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  *status = {REQUESTSTATE_FINISHED, 0, 0, 0};
  Channel* c = nullptr;
  const Request* r = RequestOf(request, &c);
  if (!r) return SNDERR_BADPARAM;
  const int whole = r->piece->Ms(static_cast<double>(r->piece->Frames()));
  status->currenttime = std::min(whole, r->piece->Ms(r->at));
  status->timetoend = whole - status->currenttime;
  status->timebuffered = status->timetoend;
  const bool plays = r == &c->requests.front() && r->hold >= 0 && r->piece->ready > 0 && (!c->voice || c->saying);
  status->state = r->piece->ready == 0 ? REQUESTSTATE_WAITING : plays ? REQUESTSTATE_PLAYING : REQUESTSTATE_QUEUED;
  return 0;
}
int SNDSTRM_vol(int stream, int volume) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  if (Channel* c = ChannelOf(stream)) c->volume = c->to = static_cast<float>(std::clamp(volume, 0, 127)), c->by = 0.0f;
  return 0;
}
int SNDSTRM_autovol(int stream, int fadetime, int volume) {
  if (fadetime < 10) return SNDSTRM_vol(stream, volume);
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  if (Channel* c = ChannelOf(stream)) {
    c->to = static_cast<float>(std::clamp(volume, 0, 127));
    c->by = (c->to - c->volume) / (static_cast<float>(fadetime) / 10.0f);
  }
  return 0;
}
int SNDSTRM_setazimuth(int stream, int azimuth, int) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  if (Channel* c = ChannelOf(stream)) c->azimuth = azimuth;
  return 0;
}
int SNDSTRM_pitchmult(int stream, int pitch) {
  std::lock_guard<std::mutex> guard(L().mixer->lock);
  if (Channel* c = ChannelOf(stream)) c->pitch = std::clamp(pitch, 0, 0xFFFF);
  return 0;
}

}  // namespace ssx::online::ea::snd
