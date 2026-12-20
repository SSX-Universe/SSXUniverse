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

#include "ai/ridermetrix.h"
#include "sound/ssxaudio.h"

#include <algorithm>
#include <cmath>
#include <map>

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
constexpr Bank kBanks[] = {{0, "data/audio/zbxsfx.bnk"}, {1, "data/audio/zboard.bnk"}, {16, "data/audio/zboardSPU.bnk"}, {10, "data/audio/land.bnk"}};
constexpr int kGruntBank = 14;

// The rider's grunts, and the number the game knows them by (cRider::getIdentity).
struct Grunts {
  const char* rider;
  const char* file;
  int identity;
};
constexpr Grunts kGrunts[] = {{"moby", "GRNT_MOB.BNK", 0}, {"kaori", "GRNT_KAO.BNK", 1}, {"allegra", "GRNT_ARI.BNK", 2}, {"mac", "GRNT_MAC.BNK", 3}, {"zoe", "GRNT_ZOE.BNK", 4},
                              {"griff", "GRNT_GRF.BNK", 5}, {"elise", "GRNT_ELI.BNK", 6}, {"nate", "GRNT_NAT.BNK", 7}, {"psymon", "GRNT_PSY.BNK", 8}, {"viggo", "GRNT_VIG.BNK", 9}};

using Patches = std::vector<std::shared_ptr<const audio::Patch>>;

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

// The game's sound library, over the stage: what it is told of a sound in a step reaches the stage at the end of it.
class Library final : public game::cSoundLibrary {
public:
  std::map<int, Patches> banks;
  std::string filesDir;
  std::vector<SongEntry> songs;
  std::shared_ptr<Song> song;
  int songNumber = -1;
  u32 songsStarted = 0;

  void Reach(Stage& stage) { stage_ = &stage; }
  void Forget() {
    stage_->StopAll(0.02f);
    stage_->SetMusic(nullptr, 0.0f);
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
  }

  int SNDBANK_play(int bank, int patch, const game::SNDPLAYOPTS* opts) override {
    const auto from = banks.find(bank);
    if (from == banks.end() || patch < 0 || static_cast<size_t>(patch) >= from->second.size() || !from->second[static_cast<size_t>(patch)]) return -1;
    const int handle = next_++;
    sounds_[handle] = {.patch = from->second[static_cast<size_t>(patch)], .voice = bank == kGruntBank, .volume = opts->vol, .pitch = opts->pitchmult, .azimuth = opts->azimuth};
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
  void SNDmastervol(int vol) override { master_ = static_cast<float>(vol) / kFull; }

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
  void SongVolume(int vol) override { stage_->SetMusicVolume(static_cast<float>(vol) / kFull * master_); }
  void SongPause(bool paused) override {
    if (song) song->Pause(paused);
  }

private:
  static constexpr float kFull = 127.0f;
  struct Sound {
    std::shared_ptr<const audio::Patch> patch;  // until it plays
    Stage::Id id = 0;
    bool voice = false, changed = false, stopped = false;
    int volume = 127, pitch = 0x1000, azimuth = 0;
    float stop = -1.0f;  // seconds to fade away in, or less than 0
  };
  Sound* Find(int handle) {
    const auto it = sounds_.find(handle);
    return it == sounds_.end() ? nullptr : &it->second;
  }
  Stage::Playing Now(const Sound& s) const {
    return {.volume = std::clamp(static_cast<float>(s.volume) / kFull, 0.0f, 1.0f) * master_, .pitch = static_cast<float>(s.pitch) / 4096.0f,
            .azimuth = static_cast<float>(s.azimuth & 0xFFFF) / 65536.0f * 6.2831853f, .group = s.voice ? Stage::Group::Voice : Stage::Group::Effects};
  }

  Stage* stage_ = nullptr;
  std::map<int, Sound> sounds_;
  int next_ = 0;
  float master_ = 1.0f;
};

// --- The race ---

class Sounds final : public online::RideSounds {
public:
  bool Load(const std::string& filesDir, std::string_view courseId, std::string_view characterId, std::string* error) {
    const auto fail = [&](const char* why) {
      if (error) *error = why;
      return false;
    };
    platform::FileReader file;
    std::vector<games::common::BigMember> members;
    if (!file.Open(platform::JoinPath(filesDir, "DATA/AUDIO/AUDIO.BIG"))) return fail("the game's sounds aren't there");
    std::vector<u8> bytes(static_cast<size_t>(std::min<u64>(file.Size(), 64u << 10)));
    if (!file.ReadAt(0, bytes.data(), bytes.size()) || !games::common::ReadBigArchive(bytes, members, nullptr, file.Size())) return fail("the game's sounds can't be read");
    for (const Bank& b : kBanks) {
      const games::common::BigMember* bank = games::common::FindBigMember(members, b.file);
      if (!bank || bank->size > (8u << 20)) return fail("a bank of the game's sounds is missing");
      bytes.resize(bank->size);
      if (!file.ReadAt(bank->offset, bytes.data(), bytes.size())) return fail("a bank of the game's sounds can't be read");
      AddBank(b.number, bytes);
    }
    const std::string_view rider = characterId.substr(std::min(characterId.rfind('/') + 1, characterId.size()));
    for (const Grunts& g : kGrunts) {
      if (online::ContentGame(characterId) != "ssx3" || rider != g.rider) continue;  // another game's rider has no voice in this one
      if (platform::ReadFile(platform::JoinPath(filesDir, std::string("DATA/AUDIO/") + g.file), bytes)) AddBank(kGruntBank, bytes);
      identity_ = g.identity;
    }
    library_.filesDir = filesDir;
    if (platform::ReadFile(platform::JoinPath(filesDir, "DATA/CONFIG/MUSIC.INF"), bytes)) library_.songs = ReadSongs({reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    if (library_.songs.empty()) log::Warn("SSX 3: no songs for this race");
    group_ = GroupOf(courseId);
    return true;
  }

  // cSSXAudio::InGameInit, as it is for a single event.
  void Begin(Stage& stage) override {
    library_.Reach(stage);
    library_.Forget();
    const int lastSong = audio_ ? audio_->Unknown62A4 : -1;
    audio_.reset();
    world_ = std::make_unique<game::cSoundWorld>();
    world_->Library = &library_;
    world_->SongGroup = group_;
    world_->Rider.Identity = identity_;
    game::SoundWorld = world_.get();
    audio_ = std::make_unique<game::cSSXAudio>();
    audio_->Unknown62A4 = lastSong;
    for (const SongEntry& s : library_.songs) {
      game::tSong song{.mPathLevel = static_cast<int>(std::lround(s.level * 100.0f))};
      for (const int kind : s.kinds) {
        if (kind >= 0 && kind < 5) song.Groups[kind] = true;
      }
      audio_->mSongs.push_back(song);
      audio_->mNumFESongs = audio_->mNumSongs = static_cast<int>(audio_->mSongs.size());
      audio_->MUSIC_AddActiveSong(audio_->mNumSongs - 1);
    }
    began_ = done_ = false;
    clock_ = 0.0;
    ticks_ = 0.0f;
    if (audio_->mNumSongs > 0) {
      audio_->PickRandomSong();
      audio_->StartEventMusic(0x24);
      log::Info("SSX 3: the song is {}", Utf8(library_.songs[static_cast<size_t>(library_.songNumber)].title));
    }
  }

  void Play(i32 sound, audio::Stage& stage) override {
    (void)stage;  // the library has it
    game::SoundWorld = world_.get();
    if (audio_ && sound >= 0 && sound < game::keMenuSoundType_Num) audio_->MenuSound(static_cast<game::eMenuSoundType>(sound));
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
    Enter(stage);
    Look(now, show);
    Others(now);
    if (!began_) audio_->BeginAllRiderSound();
    Race(now);
    for (const RideNoise::Call& call : show.noise.calls) Tell(call, world_->Rider);
    for (size_t i = 0; i < heard_.size(); ++i) {
      for (const RideNoise::Call& call : heard_[i]) Tell(call, world_->Others[i]);
    }
    // A hundred times a second, whatever the race's steps are.
    for (ticks_ += now.step * 100.0f; ticks_ >= 1.0f; ticks_ -= 1.0f) audio_->MONITOR_Update();
    audio_->Update(now.step);
    library_.Flush();
    began_ = true;
  }

  void Pause(bool paused, Stage& stage) override {
    if (!audio_) return;
    Enter(stage);
    world_->Paused = paused;
    if (paused) audio_->PauseAudio();
    else audio_->ResumeAudio();
    library_.Flush();
  }

private:
  void AddBank(int number, std::span<const u8> bytes) {
    Patches& sounds = library_.banks[number];
    const u32 count = bytes.size() >= 8 ? u32{bytes[6]} | u32{bytes[7]} << 8 : 0;
    sounds.assign(count, nullptr);
    for (u32 i = 0; i < count; ++i) {
      games::common::EaPatch patch;
      if (games::common::ReadEaBankPatch(bytes, i, patch)) sounds[i] = ToPatch(std::move(patch));
    }
  }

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
    r.AirPredictor.SimDone = n.flightKnown;
    r.AirPredictor.TotalAirTime = n.flight, r.AirPredictor.CurAirTime = n.flown, r.AirPredictor.ApexTime = n.top;
  }

  // How the player is now, and where they are heard from.
  void Look(const online::SoundMoment& now, const RideShow& show) {
    game::cSoundRider& r = world_->Rider;
    Hear(r, show.noise);
    r.BoostBar = show.boost;
    for (const Effect& e : show.effects) {
      if (e.id == game::kHFX_CurrentPower && e.lasts > 0.0f) r.BoostBar = e.Part();
    }
    r.PostFinishSec = now.phase == online::RidePhase::Finished ? 0.0f : -1.0f;
    world_->State = now.phase == online::RidePhase::Riding ? 4 : 0;
    const Vec3 right = now.ear.Right(), forward = now.ear.Forward(), up = Cross(right, forward), at = now.ear.position * 100.0f;
    const auto three = [](Vec3 v) { return game::t3Vector(v.x, v.y, v.z); };
    world_->CamMat.Right = three(right), world_->CamMat.Up = three(up), world_->CamMat.Forward = three(forward), world_->CamMat.P = three(at);
    world_->CameraPos = game::t4Vector(at.x, at.y, at.z, 1.0f);
  }

  // The others, as the game hears riders who aren't its local human: their glide loops, landings, wipeouts and grunts, only
  // near the camera. Computer riders here say all they did; of those whom another machine moves, only how they move is
  // known, so lifting off and landing are made out from that.
  void Others(const online::SoundMoment& now) {
    while (world_->Others.size() < now.others.size()) {
      game::cSoundRider& r = world_->Others.emplace_back();
      r.Human = false, r.Local = false;
      r.ViewIndex = -1;
      r.Orientation.P = game::t4Vector(0.0f, 0.0f, -1.0e7f, 1.0f);  // nowhere to be heard until they are there
      r.Motion = game::MS_Static;
      if (began_) audio_->BeginRiderSound(&r);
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
        const RideNoise& n = static_cast<const RideShow&>(*them->details).noise;
        Hear(r, n);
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
    if (now.starts) {
      for (const int count : {3, 2, 1}) {
        if (before < -count && now.clock >= -count) audio_->CountdownBeep(count);
      }
      if (before < 0.0 && now.clock >= 0.0) audio_->CountdownGateDrop();
    } else if (!began_) {
      audio_->MUSIC_EventIfChanged(0);
    }
    if (!done_ && now.phase == online::RidePhase::Finished) {
      done_ = true;
      audio_->OnFinishEvent(&world_->Rider);
    }
  }

  // What the ride told the game's sound system, with what the rider was on just then.
  void Tell(const RideNoise::Call& c, game::cSoundRider& rider) {
    game::cSSXAudio& a = *audio_;
    game::cSoundRider* r = &rider;  // what only the game's local human hears, its sound system's own code keeps to them
    const game::eMotionState motion = r->Motion;
    const game::eSurfaceType surface = r->SurfaceType;
    r->Motion = static_cast<game::eMotionState>(c.motion);
    r->SurfaceType = static_cast<game::eSurfaceType>(c.surface);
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
      case game::kSC_PointsEvent: a.PointsEvent(r, c.b); break;
      case game::kSC_MaxPowerEvent: a.MaxPowerEvent(r); break;
      case game::kSC_LoseMaxPowerEvent: a.LoseMaxPowerEvent(r); break;
      case game::kSC_UberRailDeny: a.UberRailDeny(r); break;
      case game::kSC_StartUberSpin: a.StartUberSpin(r); break;
      case game::kSC_EndUberSpin: a.EndUberSpin(r); break;
      case game::kSC_LandedUberTrick: a.LandedUberTrick(r, c.b, static_cast<int>(c.a)); break;
      case game::kSC_SetRailSurface: a.SetRailSurface(c.b); break;
    }
    r->Motion = motion;
    r->SurfaceType = surface;
  }

  Library library_;
  std::unique_ptr<game::cSoundWorld> world_;
  std::unique_ptr<game::cSSXAudio> audio_;
  mutable std::shared_ptr<const online::SongPlaying> playing_;
  std::vector<std::vector<RideNoise::Call>> heard_;  // what each of the others did in this step
  std::vector<float> fallSpeed_;                     // cm/s up, of those whom another machine moves
  int identity_ = 10, group_ = 0;
  bool began_ = false, done_ = false;
  double clock_ = 0.0;
  float ticks_ = 0.0f;
};

}  // namespace

std::unique_ptr<online::RideSounds> MakeSounds(const std::string& filesDir, std::string_view courseId, std::string_view characterId, std::string* error) {
  auto sounds = std::make_unique<Sounds>();
  if (!sounds->Load(filesDir, courseId, characterId, error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::ssx3
