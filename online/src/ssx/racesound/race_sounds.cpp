// SSX (2000)'s sound system between SSX Online's race and its mixer: each step it is told how the riders are and what the ride's
// code asked of it (RideShow), as the game's own race would tell it. This file is ours.
#include "race_sounds.h"

#include "../hud/hudsounds.h"
#include "../../ea/sound/soundlib.h"
#include "ssx/online/content.h"
#include "bxaudio.h"
#include "bxspeech.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace ssx::online::ssx1 {
namespace sound {

cSoundAppMan* cSoundAppMan::TheAppMan = 0;

}  // namespace sound

namespace {

using namespace sound;

constexpr double kCountdown = 2.5;  // cCountdownHandler: 300 by 2 a tick; its beeps come from the race display
constexpr SoundLibrary::Game kLibrary = {"SSX (2000)", {"DATA/AUDIO/AUDIO.BIG", "DATA/AUDIO/MUSIC.BIG", "DATA/SPEECH/SPEECH.BIG"}};

// The copied code has room for one race: whoever comes last has it.
class SystemUser {
protected:
  ~SystemUser() = default;
  bool Has() const { return owner_ == this; }
  void TakeOver() {
    if (owner_ && owner_ != this) owner_->GiveUp();
    owner_ = this;
  }
  virtual void TearDown() = 0;
  void GiveUp() {
    TearDown();
    owner_ = nullptr;
  }

private:
  static SystemUser* owner_;
};
SystemUser* SystemUser::owner_ = nullptr;

t3Vector ThreeOf(Vec3 v) { return t3Vector(v.x, v.y, v.z); }

// Where it is all heard from.
void Hear(const CameraView& ear, cSoundBoarder* whose, tSoundView& view) {
  view.Boarder = whose;
  const Vec3 ahead = ear.Forward(), right = ear.Right(), up = Cross(right, ahead), from = ear.position * 100.0f;
  view.View.Matrix = {ThreeOf(right), ThreeOf(up), ThreeOf(ahead), ThreeOf(from)};
  view.View.Position = t4Vector(from.x, from.y, from.z, 1.0f);
}
// For each of the players here.
void HearAll(const SoundMoment& now, cSoundGame& race) {
  Hear(now.ear, &race.Riders[0], race.Views[0]);
  for (int v = 1; v < race.NumViews; ++v) {
    const size_t p = static_cast<size_t>(v) - 1;
    Hear(p < now.players.size() ? now.players[p].ear : now.ear, &race.Riders[v], race.Views[v]);
  }
}

class RaceSounds final : public RideSounds, SystemUser {
public:
  RaceSounds(const std::string& filesDir, std::string track, int venue, int announcer, bool gate)
      : library_(filesDir, kLibrary), track_(std::move(track)), venue_(venue), announcer_(announcer), gate_(gate) {}
  ~RaceSounds() override {
    if (Has()) GiveUp();
  }
  bool Open(std::string* error) { return library_.Open(error); }

  void SetPlayers(size_t players) override { app_.Race.NumViews = static_cast<int>(std::clamp<size_t>(players, 1, sound::kMostViews)); }

  void Begin(audio::Stage& stage) override {
    TakeOver();
    library_.Reach(stage);
    begins_ = true;
    paused_ = false;
  }

  void Step(const SoundMoment& now, audio::Stage& stage) override {
    if (!Has()) return;
    library_.Reach(stage);
    Enter();
    Take(now);
    if (begins_) SetUp(now);
    const auto* mine = ShowOf(now.rider);
    if (mine) {
      for (const tHeard& heard : mine->heard) Hear(heard, *mine);
    }
    Count(now);
    gpBXAudio->Update(now.step);
    library_.Advance(now.step);
    library_.Flush();
  }

  void Play(i32 what, audio::Stage& stage) override {
    if (!Has() || !gpBXAudio) return;
    library_.Reach(stage);
    Enter();
    switch (what) {
      case hud::kHUDSound_PointsCount: gpBXAudio->PlayPointsCount(); break;
      case hud::kHUDSound_CountdownBeep: gpBXAudio->CountdownBeep(); break;
      case hud::kHUDSound_BoostSection: gpBXAudio->PlayBoostSectionFull(); break;
      case hud::kHUDSound_TenSeconds: gpBXAudio->SayTenSecondsLeft(); break;
      case hud::kHUDSound_MenuMove: gpBXAudio->PlayMenuMove(); break;
      case hud::kHUDSound_MenuSelect: gpBXAudio->PlayMenuSelect(); break;
      case hud::kHUDSound_Results: gpBXAudio->SayResultsScreen(); break;
      default: break;  // the pieces of the boost meter are silent in the game too
    }
    library_.Flush();
  }

  void Pause(bool paused, audio::Stage& stage) override {
    if (!Has() || !gpBXAudio || paused == paused_) return;
    paused_ = paused;
    library_.Reach(stage);
    Enter();
    if (paused) gpBXAudio->PauseAudio();
    else gpBXAudio->ResumeAudio();
    library_.Flush();
  }

private:
  void Enter() {
    SoundLibrary::Now = &library_;
    cSoundAppMan::TheAppMan = &app_;
  }
  cSoundBoarder* Me() { return &app_.Race.Riders[0]; }
  static const RideShow* ShowOf(const RiderState& rider) {
    return rider.details && std::string_view(rider.details->GameId()) == "ssx" ? static_cast<const RideShow*>(rider.details.get()) : nullptr;
  }

  // How everybody is now.
  void Take(const SoundMoment& now) {
    const int count = static_cast<int>(std::min<size_t>(now.others.size() + 1, kMaxSoundRiders));
    app_.AI.NumberOfRiders = count;
    app_.AI.CurrentAIState = now.clock < 0.0 ? ride::AIS_Countdown : ride::AIS_Race;
    app_.TimerTick += now.step * 60.0f;
    app_.GameData.Roster.Track = venue_, app_.GameData.Roster.Announcer = announcer_;
    app_.GameData.Roster.Mode = now.event == EventKind::Slopestyle ? ride::kGameModePracticeShowoff : now.event == EventKind::Freeride ? ride::kGameModePracticeFreeride : now.event == EventKind::Knockdown ? ride::kGameModePracticeKnockdown : ride::kGameModePracticeRace;
    for (int i = 0; i < count; ++i) {
      const RiderState* state = i == 0 ? &now.rider : now.others[static_cast<size_t>(i - 1)];
      cSoundBoarder& to = app_.Race.Riders[i];
      Place(i, state, to);
      const RideShow* show = state ? ShowOf(*state) : nullptr;
      if (!show) continue;
      const RideShow::Sounding& s = show->sounding;
      to.SlipDir = s.slip;
      to.Lean.X = s.lean, to.DigForce = s.dig, to.LastLandSpeed = s.landSpeed;
      to.BoostPowerBar = show->boost;
      to.MotionState = s.motion, to.ControlState = show->control, to.SurfaceType = show->surface;
      to.RaceRanking = std::clamp(s.ranking, 0, count - 1), to.FinishTime = s.finishTime;
      to.AirPredictor.TotalAirTime = s.airTotal, to.AirPredictor.CurAirTime = s.airNow;
      to.AirPredictor.AirTimeLeft = s.airLeft, to.AirPredictor.ApexTimeLeft = s.airApex;
      entries_[i].Rider = s.rider, entries_[i].Speaker = s.speaker;
    }
    Me()->RaceRanking = std::clamp(now.place > 0 ? now.place : now.standing, 1, count) - 1;  // from 0; as everybody else has it, and the display
    for (size_t p = 0; p < now.players.size(); ++p) {
      if (static_cast<int>(p) + 1 < count) app_.Race.Riders[p + 1].RaceRanking = std::clamp(now.players[p].place > 0 ? now.players[p].place : now.players[p].standing, 1, count) - 1;
    }
    app_.Race.Watched = 0;
    if (now.watched && static_cast<int>(now.watched->other) + 1 < count && now.others[now.watched->other]) {
      app_.Race.Watched = static_cast<int>(now.watched->other) + 1;
      app_.Race.Riders[app_.Race.Watched].RaceRanking = std::clamp(now.watched->standing, 1, count) - 1;
    }
    HearAll(now, app_.Race);
  }
  // What there is to know of any game's rider.
  void Place(int i, const RiderState* state, cSoundBoarder& to) {
    to.Entry = &entries_[i];
    to.AIIndex = i;
    const bool here = i < app_.Race.NumViews;  // the game's players
    to.ViewIndex = here ? i : -1;
    to.Driver = here ? ride::kDriver_Player : ride::kDriver_Computer;
    to.Entry->SlotId = here ? i : -1;
    const Vec3 at = state ? state->board.offset * 100.0f : Vec3{0, 0, 1e7f}, velocity = state ? state->velocity * 100.0f : Vec3{};
    to.Position = t4Vector(at.x, at.y, at.z, 1.0f);
    to.Velocity = ThreeOf(velocity);
    to.Speed = std::sqrt(Dot(velocity, velocity));
    to.MotionState = state && state->inAir ? ride::MS_Air : ride::MS_Ground;
  }

  void SetUp(const SoundMoment& now) {
    begins_ = false;
    // The camera's own cues begin and end the announcer's introduction (kHeard_Prerace, kHeard_PreraceEnd).
    counting_ = started_ = false;
    if (gpBXAudio) {
      gpBXAudio->RestartEvent();
    } else {
      snprintf(app_.ModelNames, sizeof(app_.ModelNames), "%s", track_.c_str());
      SSXAUDIO_Init();
      gpBXAudio->InGameInit();
    }
  }

  // cCountdownHandler.
  void Count(const SoundMoment& now) {
    if (!counting_ && now.clock >= -kCountdown - 0.001) {  // another game's course has no cue for it
      counting_ = true;
      gpBXAudio->EndPreraceAmbience();
    }
    if (!started_ && now.clock >= 0.0) {
      started_ = true;
      gpBXAudio->StartEvent();
      if (gate_ && now.starts) gpBXAudio->GateOpens();
    }
  }

  void Hear(const tHeard& heard, const RideShow& show) {
    using namespace ride;
    sound::cBXAudio& audio = *gpBXAudio;
    const int count = app_.AI.NumberOfRiders;
    cSoundBoarder* rider = heard.Rider >= 0 && heard.Rider < count ? &app_.Race.Riders[heard.Rider] : nullptr;
    cSoundBoarder* other = heard.Other >= 0 && heard.Other < count ? &app_.Race.Riders[heard.Other] : nullptr;
    switch (heard.What) {  // those of nobody's own
      case kHeard_CameraChange: return audio.BANKMONITOR_CameraChange();
      case kHeard_Prerace: return started_ || counting_ ? void() : audio.StartPreraceAmbience();
      case kHeard_PreraceEnd:
        if (!std::exchange(counting_, true)) audio.EndPreraceAmbience();
        return;
      case kHeard_Music: return audio.MUSIC_Event(heard.Number);
      case kHeard_AnimStarted: return audio.OnAnimStarted(heard.Number);
      case kHeard_Multiplier: return audio.PlayMultiplierSound(heard.Amount);
      case kHeard_Reset: return audio.PlayReset();
      case kHeard_TimeBonus: return audio.PlayTimeBonusSound(heard.Amount);
      case kHeard_TrickGoal: return audio.PlayTrickGoalSound();
      case kHeard_SayCheckpoint: return audio.SayCheckpoint();
      case kHeard_SayCombo: return audio.SayCombo();
      case kHeard_SayPath: return audio.SayPathRemark(heard.Number);
      case kHeard_SayRepeated: return audio.SayRepeatedTrick();
      case kHeard_SayTimeUp: return audio.SayTimeUp();
      case kHeard_Takeoff: return audio.allowTrickSpeech();
      case kHeard_Rail: return audio.SetRailSurface(heard.Number);
      case kHeard_SayTrick:
        if (heard.Trick >= 0 && static_cast<size_t>(heard.Trick) < show.tricks.size()) audio.SayTrick(&show.tricks[static_cast<size_t>(heard.Trick)], heard.Number);
        return;
      default: break;
    }
    if (!rider) return;
    switch (heard.What) {
      case kHeard_CheerFinish: audio.CheerFinish(rider); break;
      case kHeard_Collision: audio.CollisionSound(rider); break;
      case kHeard_Fade: audio.FadeRiderSound(rider); break;
      case kHeard_FlipWindUp: audio.PlayFlipWindUp(rider); break;
      case kHeard_SpinWindUp: audio.PlaySpinWindUp(rider); break;
      case kHeard_Patch: audio.PlayRiderPatch(rider, static_cast<unsigned char>(heard.Number)); break;
      case kHeard_TookLead: audio.PlayTookLeadSound(rider); break;
      case kHeard_Punch: if (other) audio.Punch(rider, other); break;
      case kHeard_RiderCollision: if (other) audio.RiderCollision(rider, other); break;
      case kHeard_SayBumped: audio.SayBumped(rider, heard.Amount); break;
      case kHeard_SayPostWipeout: audio.SayPostWipeout(rider); break;
      case kHeard_SayPunch: audio.SayPunch(rider); break;
      case kHeard_SayRanking: audio.SayRankingChange(rider, static_cast<int>(heard.Amount), heard.Number); break;
      case kHeard_SayWipeout: audio.SayRiderWipeout(rider); break;
      case kHeard_SaySuccess: audio.SaySuccessfulTrick(rider); break;
      case kHeard_BoostCheck: audio.StartTurboUseCheck(rider); break;
      case kHeard_BoostDeny: audio.TurboDeny(rider); break;
      case kHeard_BoostOff: audio.TurboOff(rider); break;
      case kHeard_BoostOn: audio.TurboOn(rider, heard.Number); break;
      case kHeard_SaySpeedBoost: audio.SaySpeedBoost(rider); break;
      case kHeard_SayTrickBoost: audio.SayTrickBoost(rider); break;
      case kHeard_Tweak: audio.Tweak(rider); break;
      case kHeard_Wall: audio.WallCollision(rider); break;
      default: break;
    }
  }

  void TearDown() override {
    if (!gpBXAudio) return;
    Enter();
    gpBXAudio->InGamePurge();
    SSXAUDIO_DeInit();
    library_.Flush();
    library_.Silence();
    SoundLibrary::Now = nullptr;
    cSoundAppMan::TheAppMan = nullptr;
  }

  SoundLibrary library_;
  cSoundAppMan app_;
  tSoundEntry entries_[kMaxSoundRiders];
  const std::string track_;
  const int venue_, announcer_;
  const bool gate_;
  bool begins_ = false, paused_ = false;
  bool counting_ = false, started_ = false;  // whether the countdown and the race have been begun
};

// Who has a voice in the game's speech (eSpeaker), by their ids' last part; kSpeaker_None for others.
int SpeakerNamed(std::string_view id) {
  constexpr std::pair<std::string_view, int> kSpeakers[] = {
      {"hiro", kSpeaker_Hiro}, {"kaori", kSpeaker_Kaori}, {"jurgen", kSpeaker_Jurgen}, {"mac", kSpeaker_Mac},
      {"moby", kSpeaker_Moby}, {"zoe", kSpeaker_Zoe},     {"jp", kSpeaker_JP},         {"elise", kSpeaker_Elise}};
  const std::string_view name = id.substr(std::min(id.rfind('/') + 1, id.size()));
  const auto found = std::find_if(std::begin(kSpeakers), std::end(kSpeakers), [&](const auto& s) { return s.first == name; });
  return found != std::end(kSpeakers) ? found->second : kSpeaker_None;
}

// The riders' speech alone, for another game's race.
class Voices final : public RiderVoices, SystemUser {
public:
  Voices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer) : library_(filesDir, kLibrary), announcer_(std::move(announcer)) {
    for (const std::string& id : riders.first(std::min<size_t>(riders.size(), kMaxSoundRiders))) {
      speakers_.push_back(SpeakerNamed(id));
      speaks_.push_back(ContentGame(id) == "ssx" && speakers_.back() != kSpeaker_None);
    }
  }
  ~Voices() override {
    if (Has()) GiveUp();
  }
  bool Open(std::string* error) { return library_.Open(error); }
  bool Anybody() const { return !announcer_.track.empty() || std::find(speaks_.begin(), speaks_.end(), true) != speaks_.end(); }
  bool Speaks(size_t rider) const override { return rider < speaks_.size() && speaks_[rider]; }
  bool Talks() const override { return talks_; }

  void Begin(audio::Stage& stage) override {
    if (Has()) TearDown();  // what they still said of the race before
    TakeOver();
    library_.Reach(stage);
    Enter();
    SSXAUDIO_Init();
    gpBXAudio->VoicesLoad();
    if (!announcer_.track.empty()) gpBXAudio->AnnouncerLoad(announcer_.track.c_str());
    paused_ = started_ = halfway_ = finished_ = fell_ = false;
  }

  void Step(std::span<const Remark> remarks, const SoundMoment& now, audio::Stage& stage) override {
    if (!Has() || !gpBXAudio) return;
    library_.Reach(stage);
    Enter();
    Take(now);
    for (const Remark& r : remarks) {
      if (Speaks(r.rider) && r.rider < static_cast<size_t>(app_.AI.NumberOfRiders)) Say(r);
    }
    const bool announces = !announcer_.track.empty() && now.event != EventKind::Freeride;
    if (announces) Announce(now);
    gpBXAudio->Update(now.step);
    library_.Advance(now.step);
    library_.Flush();
    talks_ = announces && (now.clock < 1.0 || gpBXAudio->IntroWait > 0 || !gpBXAudio->SPEECH_IsReady(SPEECH_NARRATOR));
  }

  void Pause(bool paused, audio::Stage& stage) override {
    if (!Has() || !gpBXAudio || paused == paused_) return;
    paused_ = paused;
    library_.Reach(stage);
    Enter();
    if (paused) gpBXAudio->PauseAudio();
    else gpBXAudio->ResumeAudio();
    library_.Flush();
  }

private:
  void Enter() {
    SoundLibrary::Now = &library_;
    cSoundAppMan::TheAppMan = &app_;
  }

  void Take(const SoundMoment& now) {
    const size_t count = std::min(now.others.size() + 1, speakers_.size());
    app_.AI.NumberOfRiders = static_cast<int>(count);
    app_.Race.NumViews = static_cast<int>(std::min<size_t>({now.players.size() + 1, count, sound::kMostViews}));
    for (size_t i = 0; i < count; ++i) {
      const RiderState* state = i == 0 ? &now.rider : now.others[i - 1];
      cSoundBoarder& to = app_.Race.Riders[i];
      to.Entry = &entries_[i];
      to.Entry->Speaker = speakers_[i];
      const bool here = i < static_cast<size_t>(app_.Race.NumViews);  // the game's players
      to.AIIndex = static_cast<int>(i), to.ViewIndex = to.Entry->SlotId = here ? static_cast<int>(i) : -1;
      to.Driver = here ? ride::kDriver_Player : ride::kDriver_Computer;
      if (here && !now.players.empty()) to.RaceRanking = std::max((i ? now.players[i - 1].standing : now.standing) - 1, 0);
      const Vec3 at = state ? state->board.offset * 100.0f : Vec3{0, 0, 1e7f}, velocity = state ? state->velocity * 100.0f : Vec3{};
      to.Position = t4Vector(at.x, at.y, at.z, 1.0f);
      to.Velocity = ThreeOf(velocity);
      to.MotionState = state && state->inAir ? ride::MS_Air : ride::MS_Ground;
    }
    HearAll(now, app_.Race);
  }

  // What the game's own race has him say (cBXAudio::StartEvent, cBoarder::handlePathEvent), told from outside.
  void Announce(const SoundMoment& now) {
    sound::cBXAudio& audio = *gpBXAudio;
    cSoundBoarder* const me = &app_.Race.Riders[0];
    app_.GameData.Roster.Track = app_.GameData.Roster.Announcer = announcer_.venue;
    app_.GameData.Roster.Mode = now.event == EventKind::Slopestyle ? ride::kGameModePracticeShowoff : now.event == EventKind::Knockdown ? ride::kGameModePracticeKnockdown : ride::kGameModePracticeRace;
    me->RaceRanking = std::max(now.place > 0 ? now.place : now.standing, 1) - 1;
    if (!started_ && now.clock >= 0.0) started_ = true, audio.SayEventStart();
    if (audio.IntroWait > 0 && ++audio.IntroWait > 10 && audio.SPEECH_IsReady(SPEECH_NARRATOR)) audio.IntroWait = 0, audio.SayEventIntro();
    const bool fallen = now.rider.fallen && now.phase == RidePhase::Riding;
    if (fallen && !fell_ && !now.talkedOver) audio.SayWipeout(me);
    fell_ = fallen;
    if ((now.event != EventKind::Race && now.event != EventKind::Knockdown && now.event != EventKind::TimeChallenge) || now.talkedOver) return;
    if (!halfway_ && now.phase == RidePhase::Riding && now.done >= 0.5f) halfway_ = true, audio.SayPathRemark(game::PE_StandingRemark);
    if (!finished_ && now.phase == RidePhase::Finished) finished_ = true, audio.SayPathRemark(game::PE_FinishLine);
  }

  // The game's riders speak of what happens to them, never to each other.
  void Say(const Remark& r) {
    sound::cBXAudio& audio = *gpBXAudio;
    cSoundBoarder* const rider = &app_.Race.Riders[r.rider];
    switch (r.kind) {
      case Remark::Kind::Hurt:
      case Remark::Kind::Sorry: audio.SayPostWipeout(rider); break;
      case Remark::Kind::Spun:
      case Remark::Kind::Hits:
      case Remark::Kind::IsHit: audio.SayBumped(rider, 0.0f); break;
      case Remark::Kind::Passes:
      case Remark::Kind::IsPassed: break;  // the game has lines for it but never says them
      case Remark::Kind::LongJump: audio.SayHugeAir(rider); break;
      case Remark::Kind::Glad:
      case Remark::Kind::Thrilled: audio.SaySuccessfulTrick(rider); break;
    }
  }

  void TearDown() override {
    if (!gpBXAudio) return;
    Enter();
    gpBXAudio->VoicesDeInit();
    SSXAUDIO_DeInit();
    library_.Flush();
    library_.Silence();
    SoundLibrary::Now = nullptr;
    cSoundAppMan::TheAppMan = nullptr;
  }

  SoundLibrary library_;
  cSoundAppMan app_;
  tSoundEntry entries_[kMaxSoundRiders];
  std::vector<int> speakers_;  // eSpeaker, by the riders' numbers
  std::vector<bool> speaks_;
  const Announcer announcer_;
  bool started_ = false, halfway_ = false, finished_ = false, fell_ = false;  // what he has spoken of
  bool talks_ = false;   // he opens the event, or says something
  bool paused_ = false;
};

}  // namespace

std::string TrackWord(std::string_view code) {
  constexpr std::pair<std::string_view, const char*> kNames[] = {{"snow", "snowdream"}, {"mesa", "mesablanca"}, {"elysium", "elysium"}, {"aloha", "aloha"},
                                                                {"merquery", "merquery"}, {"megaplex", "megaplex"}, {"untrack", "untracked"}, {"pipe", "pipe"}};
  const auto* named = std::find_if(std::begin(kNames), std::end(kNames), [&](const auto& n) { return n.first == code; });
  return named != std::end(kNames) ? std::string(named->second) : std::string(code);
}

std::unique_ptr<RiderVoices> LoadRiderVoices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer, std::string* error) {
  auto voices = std::make_unique<Voices>(filesDir, riders, std::move(announcer));
  if (!voices->Anybody() || !voices->Open(error)) return nullptr;
  return voices;
}

std::unique_ptr<RideSounds> LoadRaceSounds(const std::string& filesDir, std::string track, int venue, int announcer, bool gate, std::string* error) {
  auto sounds = std::make_unique<RaceSounds>(filesDir, std::move(track), venue, announcer, gate);
  if (!sounds->Open(error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::ssx1
