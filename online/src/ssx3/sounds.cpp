#include "sounds.h"

#include "show.h"
#include "song.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_sound.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/online/content.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "ai/ridermetrix.h"

namespace ssx::online::ssx3 {
namespace {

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

using audio::Stage;
using On = RideNoise::On;

// --- The recordings ---

// The banks that are in memory during a race (data/config/banks.inf, [WORLD]), and the rider's grunts.
enum class Bank : u8 { Main, Board, BoardOnSnow, Land, Grunts, Count };
constexpr std::array<const char*, 4> kBanks{"data/audio/zbxsfx.bnk", "data/audio/zboard.bnk", "data/audio/zboardSPU.bnk", "data/audio/land.bnk"};

// Sounds of the main bank, by what the game plays them for.
enum Sound : int {
  kWind = 32, kCrashHit = 48, kSlide = 51, kTumble = 52, kWall = 54, kBoostStart = 74, kPoints = 77, kCount = 78, kGo = 94, kGate = 98, kBoostTick = 101,
  kUberSpin = 102, kUberLanded = 103, kUberEnds = 104, kUberLost = 105, kUberReady = 107, kDenied = 108, kTweak = 119, kBoosting = 122, kPutBack = 123
};
constexpr int kCrashInPowder = 9;  // in the bank of landings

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

// --- How loud ---

constexpr float kFull = 127.0f;
// Each kind's level on the mountain (InitSoundLevels(1)), with its volume and the one for everything where the game has
// them to begin with, at 10 of 11. Held against a recording of the game.
constexpr float kSet = 10.0f / 11.0f * (10.0f / 11.0f), kSfx = 0.8f * kSet, kBoard = 0.75f * kSet, kArcade = 0.75f * kSet, kVoice = 0.8f * kSet, kMusic = kSet;

struct Grunts {
  const char* rider;
  const char* file;
  float level;
};
constexpr Grunts kGrunts[] = {{"moby", "GRNT_MOB.BNK", 0.9f}, {"kaori", "GRNT_KAO.BNK", 0.9f}, {"allegra", "GRNT_ARI.BNK", 0.9f}, {"mac", "GRNT_MAC.BNK", 0.9f},
                              {"zoe", "GRNT_ZOE.BNK", 0.8f},  {"griff", "GRNT_GRF.BNK", 0.85f}, {"elise", "GRNT_ELI.BNK", 0.9f},  {"nate", "GRNT_NAT.BNK", 1.0f},
                              {"psymon", "GRNT_PSY.BNK", 1.0f}, {"viggo", "GRNT_VIG.BNK", 0.95f}};

// What a board does on a kind of surface (GetSurfaceProgramType).
enum class Feel : u8 { Hard, Soft, Rail };
Feel FeelOf(int surface, bool rail) {
  if (surface == 1 || surface == 2) return Feel::Soft;
  if (surface == 3) return rail ? Feel::Rail : Feel::Hard;
  return surface >= 4 ? Feel::Rail : Feel::Hard;
}

constexpr Curve kChatter{{0.00024549f, 0.0025536099f, 0.02695501f, 0.1500098f, 0.19995706f}, {0, 101, 61, 0, 0}};
constexpr std::array<Curve, 3> kGlide{{{{0.0185f, 0.094604343f, 0.3431811f, 0.70002645f, 1.0f}, {0, 16, 28, 86, 104}},
                                       {{0.0185f, 0.1f, 0.5f, 0.70002532f, 0.95100772f}, {2, 15, 32, 97, 127}},
                                       {{0.0185f, 0.1f, 0.5f, 0.6f, 0.95f}, {2, 15, 30, 50, 80}}}};
constexpr Curve kCarveHard{{0.01004235f, 0.25000069f, 0.49990532f, 0.75877541f, 1.0f}, {0, 11, 36, 71, 107}};
constexpr Curve kCarveSoft{{0.01f, 0.250008225f, 0.500005841f, 0.9f, 1.0f}, {0, 49, 59, 70, 127}};
constexpr Curve kLanding{{100, 300, 800, 1200, 2000}, {10, 28, 34, 80, 127}};
constexpr Curve kGruntLoud{{500, 1000, 1500, 2000, 2500}, {60, 75, 90, 100, 127}};

// Towards a new value, where it changes by much at once.
float Eased(float last, float now, float down, float up) {
  if (std::abs(last - now) <= 0.1f) return now;
  return last + (now - last) * (now < last ? down : up);
}

const Effect* Find(const RideShow& show, int id) {
  for (const Effect& e : show.effects) {
    if (e.id == id) return &e;
  }
  return nullptr;
}

// --- The race ---

class Sounds final : public online::RideSounds {
public:
  bool Load(const std::string& filesDir, std::string_view courseId, std::string_view characterId, std::string* error) {
    filesDir_ = filesDir;
    const auto fail = [&](const char* why) {
      if (error) *error = why;
      return false;
    };
    platform::FileReader file;
    std::vector<games::common::BigMember> members;
    if (!file.Open(platform::JoinPath(filesDir, "DATA/AUDIO/AUDIO.BIG"))) return fail("the game's sounds aren't there");
    std::vector<u8> bytes(static_cast<size_t>(std::min<u64>(file.Size(), 64u << 10)));
    if (!file.ReadAt(0, bytes.data(), bytes.size()) || !games::common::ReadBigArchive(bytes, members, nullptr, file.Size())) return fail("the game's sounds can't be read");
    for (size_t i = 0; i < kBanks.size(); ++i) {
      const games::common::BigMember* bank = games::common::FindBigMember(members, kBanks[i]);
      if (!bank || bank->size > (8u << 20)) return fail("a bank of the game's sounds is missing");
      bytes.resize(bank->size);
      if (!file.ReadAt(bank->offset, bytes.data(), bytes.size())) return fail("a bank of the game's sounds can't be read");
      AddBank(static_cast<Bank>(i), bytes);
    }
    const std::string_view rider = characterId.substr(std::min(characterId.rfind('/') + 1, characterId.size()));
    for (const Grunts& g : kGrunts) {
      if (online::ContentGame(characterId) != "ssx3" || rider != g.rider) continue;  // another game's rider has no voice in this one
      if (platform::ReadFile(platform::JoinPath(filesDir, std::string("DATA/AUDIO/") + g.file), bytes)) AddBank(Bank::Grunts, bytes);
      gruntLevel_ = kVoice * g.level;
    }
    if (platform::ReadFile(platform::JoinPath(filesDir, "DATA/CONFIG/MUSIC.INF"), bytes)) songs_ = ReadSongs({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    ChooseSongs(courseId);
    if (songs_.empty()) log::Warn("SSX 3: no songs for this race");
    return true;
  }

  void Begin(Stage& stage) override {
    stage.StopAll(0.02f);
    stage.SetMusic(nullptr, 0.0f);
    song_.reset();
    playing_.reset();
    ride_ = {};
    if (songs_.empty()) return;
    size_t pick = std::uniform_int_distribution<size_t>(0, songs_.size() - 1)(chance_);
    if (pick == lastSong_) pick = (pick + 1) % songs_.size();  // another one than the last time, if there is
    lastSong_ = pick;
    song_ = std::make_shared<Song>(filesDir_, songs_[pick], kStarts);
    stage.SetMusic(song_, kMusic * songs_[pick].level);
    playing_ = std::make_shared<online::SongPlaying>(online::SongPlaying{Utf8(songs_[pick].title), Utf8(songs_[pick].artist), Utf8(songs_[pick].album), ++turn_});
    log::Info("SSX 3: the song is {}", playing_->title);
  }

  std::shared_ptr<const online::SongPlaying> Playing() const override { return playing_; }

  void Step(const online::SoundMoment& now, Stage& stage) override {
    if (!now.rider.details || std::string_view(now.rider.details->GameId()) != "ssx3") return;
    const RideShow& show = static_cast<const RideShow&>(*now.rider.details);
    const RideNoise& n = show.noise;
    now_ = &now;
    stage_ = &stage;
    ++ride_.step;
    Race();
    Board(n);
    Happenings(n);
    Wind(n);
    Boost(n, show);
    Points(show);
    if (song_) {
      // The song is calm at first and after a crash, and gathers itself over some thirteen seconds (UpdateMusicFadeIn).
      if ((n.happened & (RideNoise::Crashes | RideNoise::PutBack)) != 0) ride_.going = 0;
      song_->SetGoing(ride_.going * 127 / kGathers);
      if (now.phase != online::RidePhase::Waiting) ride_.going = std::min(ride_.going + 1, kGathers);
    }
  }

private:
  static constexpr int kStarts = 0, kFinishes = 10;  // what songs are told (MUSIC_Event)
  static constexpr int kGathers = 800;               // steps

  struct Loop {
    Stage::Id id = 0;
    int surface = -1;
  };
  struct Ride {
    int step = 0;
    double clock = -1e9;
    bool done = false, goes = false;
    Loop glide, carve;
    float lastGlide = 0.0f, lastCarve = 0.0f;
    Stage::Id chatter = 0, lift = 0, land = 0, slide = 0, tumble = 0, boost = 0, spin = 0, points = 0, wind = 0;
    int gruntsAt = 0, wallsAt = 0, cycle = 0;
    float windAir = 0.0f, windEnds = 0.0f;
    bool boosts = false, uber = false;
    int tenths = -1, uberHalves = 0, ubers = 0, hundreds = 0, going = 0;
    float tick = 1.0f;
  };

  void AddBank(Bank bank, std::span<const u8> bytes) {
    auto& sounds = banks_[static_cast<size_t>(bank)];
    const u32 count = bytes.size() >= 8 ? u32{bytes[6]} | u32{bytes[7]} << 8 : 0;
    sounds.assign(count, nullptr);
    for (u32 i = 0; i < count; ++i) {
      games::common::EaPatch patch;
      if (games::common::ReadEaBankPatch(bytes, i, patch)) sounds[i] = ToPatch(std::move(patch));
    }
  }

  // Songs that suit the event, or all if none does (GetSongGroup). Another game's course is a race.
  void ChooseSongs(std::string_view courseId) {
    int kind = 0;
    const std::string_view code = courseId.substr(std::min(courseId.rfind('/') + 1, courseId.size()));
    for (const games::ssx3::EventCourse& c : games::ssx3::EventCourses()) {
      if (online::ContentGame(courseId) != "ssx3" || code != c.code) continue;
      using games::ssx3::CourseType;
      kind = c.type == CourseType::Slopestyle ? 1 : c.type == CourseType::BigAir ? 2 : c.type == CourseType::HalfPipe ? 3 : c.type == CourseType::Backcountry ? 4 : 0;
    }
    const auto suits = [&](const SongEntry& s) { return std::find(s.kinds.begin(), s.kinds.end(), kind) != s.kinds.end(); };
    if (std::any_of(songs_.begin(), songs_.end(), suits)) std::erase_if(songs_, [&](const SongEntry& s) { return !suits(s); });
  }

  Stage::Id Play(Bank bank, int sound, Stage::Playing how) {
    const auto& sounds = banks_[static_cast<size_t>(bank)];
    if (sound < 0 || static_cast<size_t>(sound) >= sounds.size()) return 0;
    how.volume = std::clamp(how.volume, 0.0f, 1.0f);
    return stage_->Play(sounds[static_cast<size_t>(sound)], how);
  }
  // With no place of its own.
  Stage::Id Plain(int sound, float level, float after = 0.0f, float pitch = 1.0f) { return Play(Bank::Main, sound, {.volume = level, .pitch = pitch, .after = after}); }
  // Where the rider is, heard as far as `reach` metres (cBankMonitorInstance::Dist2Vol, cSSXAudio::Calc3DPos).
  Stage::Playing AtRider(float volume, float level, float reach) const {
    const float far = std::max(Length(now_->rider.board.offset - now_->ear.position) - 1.5f, 0.0f), part = std::max(1.0f - far / reach, 0.0f);
    return {.volume = volume / kFull * level * part * part, .azimuth = online::AzimuthFrom(now_->ear, now_->rider.board.offset)};
  }
  void Instead(Stage::Id& last, Stage::Id now) {
    stage_->Stop(last, 0.01f);
    last = now;
  }

  // The countdown, the gate and the finish (CountdownBeep, CountdownGateDrop, OnFinishEvent).
  void Race() {
    const double before = ride_.clock, clock = now_->clock;
    ride_.clock = clock;
    if (now_->starts && before > -1e8) {
      for (const double beep : {-3.0, -2.0, -1.0}) {
        if (before < beep && clock >= beep) Plain(kCount, kSfx);
      }
      if (before < 0.0 && clock >= 0.0) {
        Plain(kGate, kSfx);
        Plain(kGo, kArcade);
      }
    }
    if (song_ && !ride_.goes && (clock >= 0.0 || !now_->starts)) {
      ride_.goes = true;
      song_->Go();
    }
    if (!ride_.done && now_->phase == online::RidePhase::Finished) {
      ride_.done = true;
      if (song_) song_->Happens(kFinishes);
    }
  }

  // The board: it chatters when slow, glides, and carves, each a loop with a sound for every surface (HandleChatter,
  // HandleGlide, HandleCarve).
  void Board(const RideNoise& n) {
    const bool rides = n.on == On::Ground || n.on == On::Rail;
    const int surface = SurfaceSounds(n.kind);
    const auto loop = [&](Loop& l, int which, float volume) {
      if (n.on == On::Air && FeelOf(surface, false) == Feel::Rail) l.surface = -1;  // from its start again, after a jump off it
      if (rides && l.surface != surface) {
        stage_->Stop(l.id, 0.25f);
        l.surface = surface;
        l.id = Play(surface > 3 ? Bank::Board : Bank::BoardOnSnow, surface * 8 + which, {.volume = 0.0f});
      }
      const Stage::Playing how = AtRider(rides ? volume : 0.0f, kBoard, 100.0f);
      stage_->Change(l.id, how.volume, 1.0f, how.azimuth);
    };
    if (rides && ride_.chatter == 0) ride_.chatter = Play(Bank::BoardOnSnow, 0, {.volume = 0.0f});
    const Stage::Playing chatter = AtRider(n.on == On::Ground && !ride_.done ? kChatter.At(n.speed) : 0.0f, kBoard, 100.0f);
    stage_->Change(ride_.chatter, chatter.volume, 1.0f, chatter.azimuth);

    const Feel feel = FeelOf(surface, n.on == On::Rail);
    const float slow = n.speed < 0.1f ? n.speed * 10.0f : 1.0f, turns = n.edging + n.braking;
    float glide = 0.0f, carve = 0.0f;
    if (rides) {
      ride_.lastGlide = Eased(ride_.lastGlide, n.pressure * (1.0f - turns) * slow, 0.25f, 0.25f);
      glide = kGlide[static_cast<size_t>(feel)].At(ride_.lastGlide);
      ride_.lastCarve = Eased(ride_.lastCarve, feel == Feel::Soft ? turns * slow : turns, 0.5f, 0.125f);
      carve = feel == Feel::Soft ? kCarveSoft.At(ride_.lastCarve) : feel == Feel::Hard ? kCarveHard.At(ride_.lastCarve) * slow : kFull * slow;
    }
    loop(ride_.glide, 4, glide);
    loop(ride_.carve, 3, carve);
  }

  void Grunt(const RideNoise& n, int sound) {
    constexpr int kRest = 30;  // steps from one to the next
    if (ride_.done || ride_.step < ride_.gruntsAt) return;
    ride_.gruntsAt = ride_.step + kRest;
    Stage::Playing how = AtRider(kGruntLoud.At(n.pace), gruntLevel_, 30.0f);
    how.group = Stage::Group::Voice;
    Play(Bank::Grunts, sound, how);
  }
  int OneOf(int count) { return std::uniform_int_distribution<int>(0, count - 1)(chance_); }

  // Lift, Land, WallCollision, WipeoutHit, WipeoutSlideStart, WipeoutTumbleStart, Tweak, PlayerResetEvent, PlayGrunt.
  void Happenings(const RideNoise& n) {
    const auto has = [&](u32 what) { return (n.happened & what) != 0; };
    const int surface = SurfaceSounds(n.kind);
    if (has(RideNoise::Lands)) Instead(ride_.land, Play(Bank::Land, surface * 8 + 1, AtRider(kLanding.At(n.landed), kBoard, 30.0f)));
    if (has(RideNoise::Lifts)) Instead(ride_.lift, Play(Bank::Land, surface * 8 + 2, AtRider(std::clamp(n.speed * kFull, 64.0f, kFull), kBoard, 30.0f)));
    if (has(RideNoise::Hits) && ride_.step >= ride_.wallsAt) {
      constexpr int kRest = 30;
      ride_.wallsAt = ride_.step + kRest;
      Play(Bank::Main, kWall, AtRider(kFull, kSfx, 100.0f));
    }
    if (has(RideNoise::HitsGround)) {
      const bool powder = n.kind == online::GroundKind::Powder || n.kind == online::GroundKind::DeepPowder;
      Play(powder ? Bank::Land : Bank::Main, powder ? kCrashInPowder : kCrashHit + OneOf(3), AtRider(kFull, kSfx, 30.0f));
    }
    if (has(RideNoise::Crashes)) Grunt(n, 3 + OneOf(3));  // a short one
    if (has(RideNoise::GetsUp)) Grunt(n, OneOf(3));       // a long one
    if (has(RideNoise::Bumps)) Grunt(n, ride_.cycle++ % 6);
    if (has(RideNoise::Tweaks)) Plain(kTweak, kArcade);
    if (has(RideNoise::PutBack)) Plain(kPutBack, kSfx);
    const auto fall = [&](Stage::Id& id, RideNoise::Fall which, int sound) {
      const Stage::Playing how = AtRider(kFull, kSfx, 30.0f);
      if (n.fall == which && id == 0) {
        id = Play(Bank::Main, sound, how);
      } else if (n.fall != which && id != 0) {
        stage_->Stop(id, 0.75f);
        id = 0;
      } else if (id != 0) {
        stage_->Change(id, how.volume, 1.0f, how.azimuth);
      }
    };
    fall(ride_.slide, RideNoise::Fall::Slides, kSlide);
    fall(ride_.tumble, RideNoise::Fall::Tumbles, kTumble);
  }

  // In jumps of over two seconds the wind rises until halfway to the top (UpdateMusic).
  void Wind(const RideNoise& n) {
    if (n.on != On::Air || (ride_.wind == 0 && n.flight <= 2.0f)) {
      stage_->Stop(ride_.wind, 0.25f);
      ride_.wind = 0;
      return;
    }
    if (ride_.wind == 0) {
      ride_.windAir = n.flight;
      ride_.windEnds = n.flown + std::max(n.rises * 0.5f, 0.5f);
      ride_.wind = Plain(kWind, 0.0f);
    }
    const float most = 1.0f - std::clamp(1.0f - ride_.windAir * 0.8425197f * 0.5f, 20.0f / kFull, 1.0f);
    stage_->Change(ride_.wind, most * std::min(n.flown / ride_.windEnds, 1.0f) * kSfx, 1.0f, 0.0f);
  }

  // TurboOn, TurboOff, TurboDeny, UpdateBoostBar.
  void Boost(const RideNoise& n, const RideShow& show) {
    if (n.boosts && !ride_.boosts) {
      ride_.boost = Plain(kBoosting, kArcade);
      Plain(kBoostStart, kArcade);
    } else if (!n.boosts && ride_.boosts) {
      stage_->Stop(ride_.boost, 0.05f);
    }
    ride_.boosts = n.boosts;
    if ((n.happened & RideNoise::NoBoost) != 0) Plain(kDenied, kArcade);
    if ((n.happened & RideNoise::Earns) != 0) ride_.tick = 1.0f;
    // A tick for every tenth of the bar, each a little higher.
    const Effect* bar = Find(show, game::kHFX_CurrentPower);
    const int tenths = static_cast<int>((bar ? bar->Part() : show.boost) * 10.0f);
    if (ride_.tenths >= 0 && tenths > ride_.tenths && tenths > 0) {
      Plain(kBoostTick, kArcade, 0.15f, ride_.tick);
      ride_.tick += 1.0f / 16.0f;
    }
    ride_.tenths = tenths;
  }

  // PointsEvent, MaxPowerEvent, LoseMaxPowerEvent, StartUberSpin, LandedUberTrick, and the last seconds for ubers.
  void Points(const RideShow& show) {
    if (const Effect* points = Find(show, game::kHFX_PotentialPoints)) {
      const int part = points->number % 100;
      if (part < ride_.hundreds) Instead(ride_.points, Plain(kPoints, kArcade));
      ride_.hundreds = part;
    }
    const Effect* uber = Find(show, game::kHFX_UberState);
    if (uber && !ride_.uber && !ride_.done) Plain(kUberReady, kArcade, 0.4f);
    if (!uber && ride_.uber && !ride_.done && now_->phase == online::RidePhase::Riding) Plain(kUberLost, kArcade);
    ride_.uber = uber != nullptr;
    const int halves = static_cast<int>(show.uberLeft * 2.0f);
    if (halves > 0 && halves == ride_.uberHalves - 1 && halves < 13 && (halves % 2 == 0 || halves < 5) && now_->phase == online::RidePhase::Riding) Plain(kUberEnds, kArcade);
    ride_.uberHalves = halves;
    if (const bool spins = Find(show, game::kHFX_AirUber) != nullptr && !ride_.done; spins != (ride_.spin != 0)) {
      if (spins) {
        ride_.spin = Plain(kUberSpin, kArcade);
      } else {
        stage_->Stop(ride_.spin, 0.05f);
        ride_.spin = 0;
      }
    }
    if (show.noise.ubers > ride_.ubers) Plain(kUberLanded, kArcade);
    ride_.ubers = show.noise.ubers;
  }

  std::string filesDir_;
  std::array<std::vector<std::shared_ptr<const audio::Patch>>, static_cast<size_t>(Bank::Count)> banks_;
  float gruntLevel_ = kVoice;
  std::vector<SongEntry> songs_;
  size_t lastSong_ = ~size_t{0};
  std::shared_ptr<const online::SongPlaying> playing_;
  u32 turn_ = 0;
  std::shared_ptr<Song> song_;
  std::mt19937 chance_{std::random_device{}()};  // what a player hears is their own; the ride never depends on it
  Ride ride_;
  const online::SoundMoment* now_ = nullptr;  // during a step
  Stage* stage_ = nullptr;
};

}  // namespace

float Curve::At(float value) const {
  if (value < from[0]) return to[0];
  for (size_t i = 1; i < from.size(); ++i) {
    if (from[i - 1] <= value && value < from[i]) return to[i - 1] + (value - from[i - 1]) * (to[i] - to[i - 1]) / (from[i] - from[i - 1]);
  }
  return to.back();
}

int SurfaceSounds(online::GroundKind kind) {
  using online::GroundKind;
  switch (kind) {
    case GroundKind::Powder: case GroundKind::DeepPowder: case GroundKind::OffTrack: return 1;
    case GroundKind::LooseSnow: return 2;
    case GroundKind::Ice: return 3;
    case GroundKind::Rock: case GroundKind::Gravel: case GroundKind::Hazard: return 7;
    case GroundKind::Wood: return 5;
    case GroundKind::Metal: return 4;
    case GroundKind::Glass: return 8;
    default: return 0;
  }
}

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, std::string* error) {
  auto sounds = std::make_unique<Sounds>();
  if (!sounds->Load(filesDir, courseId, characterId, error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::ssx3
