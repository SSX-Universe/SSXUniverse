// SSX Tricky's sound system between SSX Online's race and its mixer: each step it is told how the riders are and what the ride's
// code asked of it (RideShow), as the game's own race would tell it. This file is ours.
#include "race_sounds.h"

#include "../hud/hudsounds.h"
#include "../../ea/sound/soundlib.h"
#include "ssx/online/content.h"
#include "ssxSpeech.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace ssx::online::tricky {
namespace sound {

cSoundAppMan* cSoundAppMan::TheAppMan = 0;

}  // namespace sound

namespace {

using namespace sound;

constexpr double kCountdown = 2.5;  // cCountdownHandler: 300 by 2 a tick, with a beep every 60
constexpr double kBeepEvery = 0.5;
constexpr SoundLibrary::Game kLibrary = {"SSX Tricky", {"DATA/AUDIO/AUDIO.BIG", "DATA/AUDIO/MUSIC.BIG", "DATA/AUDIO/SPEECH.BIG"}};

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
  RaceSounds(const std::string& filesDir, std::string track, int venue) : library_(filesDir, kLibrary), track_(std::move(track)), venue_(venue) {}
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
    gpBXAudio->UpdateAudio(1, now.step);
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
      case hud::kHUDSound_TenSeconds: SayTenSecondsLeft(gpBXAudio, Me()); break;
      case hud::kHUDSound_MenuMove: gpBXAudio->PlayMenuMove(); break;
      case hud::kHUDSound_MenuSelect: gpBXAudio->PlayMenuSelect(); break;
      case hud::kHUDSound_MenuBack: gpBXAudio->PlayMenuBack(); break;
      case hud::kHUDSound_Results: gpBXAudio->SayResultsScreen(); break;
      default: break;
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
    return rider.details && std::string_view(rider.details->GameId()) == "tricky" ? static_cast<const RideShow*>(rider.details.get()) : nullptr;
  }

  // How everybody is now.
  void Take(const SoundMoment& now) {
    const int count = static_cast<int>(std::min<size_t>(now.others.size() + 1, kMaxSoundRiders));
    app_.AI.NumberOfRidersAllocated = count;
    app_.AI.Tick++;
    tSoundRoster& roster = app_.GameData.Roster;
    roster.Count = count;
    roster.Course = venue_;
    roster.Mode = now.event == EventKind::Slopestyle ? kGameModePracticeShowoff : now.event == EventKind::Freeride ? kGameModePracticeFreeride : now.event == EventKind::Knockdown ? kGameModePracticeKnockdown : now.event == EventKind::TimeChallenge ? kGameModePracticeTimedRace : kGameModePracticeRace;
    for (int i = 0; i < count; ++i) {
      const RiderState* state = i == 0 ? &now.rider : now.others[static_cast<size_t>(i - 1)];
      cSoundBoarder& to = app_.Race.Riders[i];
      tSoundEntry& entry = roster.Entries[i];
      to.Entry = &entry;
      const bool here = i < app_.Race.NumViews;  // the game's players
      to.AIIndex = i;
      to.ViewIndex = here ? i : -1;
      to.Driver = here ? kDriver_Player : kDriver_Computer;
      entry.SlotId = here ? i : -1;
      if (!state) {
        to.Position = t4Vector(0.0f, 0.0f, 1e7f, 1.0f);
        continue;
      }
      const auto cm = [](Vec3 v) { return t3Vector(v.x * 100.0f, v.y * 100.0f, v.z * 100.0f); };
      to.Position = t4Vector(state->board.offset.x * 100.0f, state->board.offset.y * 100.0f, state->board.offset.z * 100.0f, 1.0f);
      to.Velocity = cm(state->velocity);
      const RideShow* show = ShowOf(*state);
      if (!show) {
        to.MotionState = state->inAir ? MS_Air : MS_Ground;
        continue;
      }
      const RideShow::Sounding& s = show->sounding;
      to.SlipDir = s.slip, to.PathHeading = t3Vector(std::cos(s.pathHeading), std::sin(s.pathHeading), 0.0f);
      to.Lean.X = s.lean, to.DigForce = s.dig, to.LastLandSpeed = s.landSpeed, to.InAirSec = s.sinceTouch;
      to.BoostPowerBar = show->boost, to.UberStateSec = show->uberLeft;
      to.MotionState = s.motion, to.SurfaceType = show->surface, to.WipeoutSurfaceType = s.wipeoutSurface;
      to.RaceRanking = std::clamp(s.ranking, 0, count - 1), to.FinishTime = s.finishTime;
      to.PissedOff = s.pissedOff;
      to.PissedAIIndex = s.pissedAt >= 0 && s.pissedAt < count ? s.pissedAt : -1;
      if (to.PissedAIIndex < 0) to.PissedOff = 0;
      to.AirPredictor.TotalAirTime = s.airTotal, to.AirPredictor.CurAirTime = s.airNow;
      to.AirPredictor.AirTimeLeft = s.airLeft, to.AirPredictor.ApexTimeLeft = s.airApex;
      to.RiderMetrix = show->score;
      std::copy(s.slots.begin(), s.slots.end(), to.Slots);
      entry.Rider = s.rider, entry.Speaker = s.speaker, entry.Rank = s.rank;
      tSoundRecord& record = app_.GameData.Results.Records[i];
      const auto& totals = show->score.Totals;
      record.SumTick = static_cast<int>(totals.SumTick), record.NumResets = totals.NumResets, record.NumWipeouts = totals.NumWipeouts;
      record.NumFrags = totals.NumFrags, record.TotalPoints = totals.TotalPoints, record.AttackPoints[0] = s.slots[0].AttackPoints;
    }
    for (int i = 0; i < count; ++i) {
      app_.GameData.Results.Order[i] = i;
      for (int k = 0; k < count; ++k) {
        const int a = roster.Entries[i].Rider, b = roster.Entries[k].Rider;
        if (a >= 0 && a < cSoundAggression::kNum && b >= 0 && b < cSoundAggression::kNum) app_.Aggression.Relations[a][b] = static_cast<tRelation>(app_.Race.Riders[i].Slots[k].Relation);
      }
    }
    std::stable_sort(app_.GameData.Results.Order, app_.GameData.Results.Order + count, [&](int a, int b) { return app_.Race.Riders[a].RaceRanking < app_.Race.Riders[b].RaceRanking; });
    const auto came = [&](int who, i32 place) {  // as everybody else has it
      if (place <= 0) return;
      int* const order = app_.GameData.Results.Order;
      int* const to = order + std::min(place, count) - 1;
      int* const from = std::find(order, order + count, who);
      if (from < to) std::rotate(from, from + 1, to + 1);
      else std::rotate(to, from, from + 1);
    };
    came(0, now.place);
    for (int v = 1; v < app_.Race.NumViews; ++v) {
      if (static_cast<size_t>(v) <= now.players.size() && v < count) came(v, now.players[static_cast<size_t>(v - 1)].place);
    }
    app_.Race.Watched = 0;
    if (now.watched && static_cast<int>(now.watched->other) + 1 < count && now.others[now.watched->other]) {
      app_.Race.Watched = static_cast<int>(now.watched->other) + 1;
      app_.Race.Riders[app_.Race.Watched].RaceRanking = std::clamp(now.watched->standing, 1, count) - 1;
    }
    HearAll(now, app_.Race);
  }

  void SetUp(const SoundMoment& now) {
    begins_ = false;
    counting_ = started_ = false;
    beeps_ = 0;
    if (gpBXAudio) {
      gpBXAudio->RestartEvent();
    } else {
      snprintf(app_.ModelNames, sizeof(app_.ModelNames), "%s", track_.c_str());
      SSXAUDIO_Init(keSOUNDDEF_MODE_STEREO);
      gpBXAudio->InGameLoad();
      gpBXAudio->InGameInit();
    }
    if (!now.starts) beeps_ = 100;
  }

  // cPreRaceHandler and cCountdownHandler.
  void Count(const SoundMoment& now) {
    if (!counting_ && now.clock >= -kCountdown - 0.001) {
      counting_ = true;
      gpBXAudio->EndPreraceAmbience();
    }
    if (!started_ && now.clock < 0.0) {
      const int due = static_cast<int>(std::floor((now.clock + kCountdown + 0.001) / kBeepEvery));
      if (due > beeps_) gpBXAudio->CountdownBeep();
      beeps_ = std::max(beeps_, due);
    }
    if (!started_ && now.clock >= 0.0) {
      started_ = true;
      gpBXAudio->StartEvent();
    }
  }

  void Hear(const tHeard& heard, const RideShow& show) {
    sound::cBXAudio& audio = *gpBXAudio;
    const int count = app_.AI.NumberOfRidersAllocated;
    cSoundBoarder* rider = heard.Rider >= 0 && heard.Rider < count ? &app_.Race.Riders[heard.Rider] : nullptr;
    cSoundBoarder* other = heard.Other >= 0 && heard.Other < count ? &app_.Race.Riders[heard.Other] : nullptr;
    switch (heard.What) {  // those of nobody's own
      case kHeard_Multiplier: return audio.PlayMultiplierSound(heard.Amount);
      case kHeard_TimeBonus: return audio.PlayTimeBonusSound(heard.Amount);
      case kHeard_TrickGoal: return audio.PlayTrickGoalSound();
      case kHeard_Tunnel: return audio.RequestTunnelAmbience(heard.Number);
      case kHeard_TunnelStop: return audio.StopTunnelAmbience();
      case kHeard_Music: return audio.MUSIC_Event(heard.Number == ride::RACE_MUSIC_FINISH ? sound::RACE_MUSIC_FINISH : heard.Number);
      case kHeard_AnimStarted: return audio.OnAnimStarted(heard.Number);
      default: break;
    }
    if (!rider) return;
    switch (heard.What) {
      case kHeard_CheerFinish: audio.CheerFinish(rider); break;
      case kHeard_Fade: audio.FadeRiderSound(rider); break;
      case kHeard_Land: audio.Land(rider, heard.Amount); break;
      case kHeard_Lift: audio.Lift(rider, heard.Number); break;
      case kHeard_MaxPower: audio.MaxPowerEvent(rider); break;
      case kHeard_Mute: audio.MuteBoardSounds(rider); break;
      case kHeard_Unmute: audio.UnmuteBoardSounds(rider); break;
      case kHeard_GrabHeld: audio.OnGrabHeld(rider); break;
      case kHeard_Reset: audio.PlayReset(rider); break;
      case kHeard_Script: audio.PlayScriptEvent(rider, heard.Number); break;
      case kHeard_Punch: if (other) audio.Punch(rider, other); break;
      case kHeard_MusicEvent: {
        int event = heard.Number;
        audio.RiderMusicEvent(rider, &event, static_cast<int>(heard.Amount));
        break;
      }
      case kHeard_Checkpoint: audio.SayCheckpoint(rider); break;
      case kHeard_BigJump: audio.SayPathBigJump(rider); break;
      case kHeard_Ranking: audio.SayRankingChange(rider, static_cast<int>(heard.Amount), heard.Number); break;
      case kHeard_Angry: if (other) audio.SayRiderAngry(rider, other); break;
      case kHeard_ShortcutComplete: audio.SayShortcutComplete(rider, heard.Number); break;
      case kHeard_ShortcutStart: audio.SayShortcutStart(rider, heard.Number); break;
      case kHeard_Trick:
        if (heard.Trick >= 0 && static_cast<size_t>(heard.Trick) < show.tricks.size()) audio.SayTrick(rider, &show.tricks[static_cast<size_t>(heard.Trick)], heard.Number);
        break;
      case kHeard_Takeoff: audio.allowTrickSpeech(); break;
      case kHeard_Rail: audio.SetRailSurface(heard.Number); break;
      case kHeard_BoostCheck: audio.StartTurboUseCheck(rider); break;
      case kHeard_UberBeat: audio.StartUberBeat(rider); break;
      case kHeard_BoostDeny: audio.TurboDeny(rider); break;
      case kHeard_BoostOff: audio.TurboOff(rider); break;
      case kHeard_BoostOn: audio.TurboOn(rider, heard.Number); break;
      case kHeard_SpeedBoost: PlaySpeedBoost(&audio, rider); break;
      case kHeard_TrickBoost: PlayTrickBoost(&audio, rider); break;
      case kHeard_Tweak: audio.Tweak(rider); break;
      case kHeard_Wall: audio.WallCollision(rider); break;
      case kHeard_Wipeout: audio.Wipeout(rider, heard.Amount); break;
      case kHeard_WipeoutHit: audio.WipeoutHit(rider); break;
      case kHeard_SlideEnd: audio.WipeoutSlideEnd(rider); break;
      case kHeard_SlideStart: audio.WipeoutSlideStart(rider); break;
      case kHeard_SayPunch: SayPunch(&audio, rider); break;
      case kHeard_SayBump: if (other) PlayBumpSpeech(&audio, rider, other, heard.Number, static_cast<int>(heard.Amount)); break;
      case kHeard_SayKnockdown: if (other) SayKnockdown(&audio, rider, other); break;
      case kHeard_SayBumped: SayBumped(&audio, rider, heard.Number); break;
      case kHeard_SayBad: SayBadReaction(&audio, rider); break;
      case kHeard_SayGood: SayGoodReaction(&audio, rider, heard.Amount); break;
      case kHeard_SayTo: if (other) SayToRider(&audio, rider, other); break;
      case kHeard_SayUber: SayUberTrick(&audio, rider); break;
      case kHeard_SayRepeated: SayRepeatedTrick(&audio, rider); break;
      case kHeard_SayScore: SayScoreEvent(&audio, rider, heard.Number, static_cast<int>(heard.Amount)); break;
      case kHeard_ChangePosition: {
        const int from = static_cast<int>(heard.Amount);
        if (other) audio.ChangePosition(rider, other, other, from, heard.Number);
        break;
      }
      default: break;  // the course's own sounds play what it does (CourseSounds)
    }
  }

  void TearDown() override {
    if (!gpBXAudio) return;
    Enter();
    gpBXAudio->InGameDeInit();
    gpBXAudio->InGamePurge();
    SSXAUDIO_DeInit();
    library_.Flush();
    library_.Silence();
    SoundLibrary::Now = nullptr;
    cSoundAppMan::TheAppMan = nullptr;
  }

  SoundLibrary library_;
  cSoundAppMan app_;
  const std::string track_;
  const int venue_;
  bool begins_ = false, paused_ = false;
  bool counting_ = false, started_ = false;
  int beeps_ = 0;
};

// Who has a voice in the game's speech (kSpeechCharacter_), by their ids' last part; RIDER_NONE for others.
int SpeakerNamed(std::string_view id) {
  constexpr std::pair<std::string_view, int> kSpeakers[] = {
      {"eddie", RIDER_EDDIE}, {"kaori", RIDER_KAORI}, {"luther", RIDER_LUTHER}, {"mac", RIDER_MAC}, {"moby", RIDER_MOBY}, {"zoe", RIDER_ZOE},
      {"jp", RIDER_JP}, {"elise", RIDER_ELISE}, {"psymon", RIDER_PSYMON}, {"seeiah", RIDER_SEEIAH}, {"brodi", RIDER_BRODI}, {"marisol", RIDER_MARISOL}};
  const std::string_view name = id.substr(std::min(id.rfind('/') + 1, id.size()));
  const auto found = std::find_if(std::begin(kSpeakers), std::end(kSpeakers), [&](const auto& s) { return s.first == name; });
  return found != std::end(kSpeakers) ? found->second : RIDER_NONE;
}

// The riders' speech alone, for another game's race.
class Voices final : public RiderVoices, SystemUser {
public:
  Voices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer) : library_(filesDir, kLibrary), announcer_(std::move(announcer)) {
    for (const std::string& id : riders.first(std::min<size_t>(riders.size(), kMaxSoundRiders))) {
      // Whom one of them talks to can be the other game's rider of that name, whom they call by it.
      speakers_.push_back(SpeakerNamed(id));
      speaks_.push_back(ContentGame(id) == "tricky" && speakers_.back() != RIDER_NONE);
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
    SSXAUDIO_Init(keSOUNDDEF_MODE_STEREO);
    gpBXAudio->VoicesLoad();
    if (!announcer_.track.empty()) gpBXAudio->AnnouncerLoad(announcer_.venue);
    paused_ = started_ = halfway_ = finished_ = fell_ = false;
    placed_ = -1;
  }

  void Step(std::span<const Remark> remarks, const SoundMoment& now, audio::Stage& stage) override {
    if (!Has() || !gpBXAudio) return;
    library_.Reach(stage);
    Enter();
    Take(now);
    for (const Remark& r : remarks) {
      if (Speaks(r.rider) && r.rider < static_cast<size_t>(app_.AI.NumberOfRidersAllocated)) Say(r);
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
    app_.AI.NumberOfRidersAllocated = static_cast<int>(count);
    app_.Race.NumViews = static_cast<int>(std::min<size_t>({now.players.size() + 1, count, sound::kMostViews}));
    app_.AI.Tick++;
    tSoundRoster& roster = app_.GameData.Roster;
    roster.Count = static_cast<int>(count);
    roster.Course = announcer_.venue;
    roster.Mode = now.event == EventKind::Slopestyle ? kGameModePracticeShowoff : now.event == EventKind::Freeride ? kGameModePracticeFreeride : now.event == EventKind::Knockdown ? kGameModePracticeKnockdown : now.event == EventKind::TimeChallenge ? kGameModePracticeTimedRace : kGameModePracticeRace;
    for (size_t i = 0; i < count; ++i) {
      const RiderState* state = i == 0 ? &now.rider : now.others[i - 1];
      cSoundBoarder& to = app_.Race.Riders[i];
      to.Entry = &roster.Entries[i];
      to.Entry->Speaker = to.Entry->Rider = speakers_[i];
      const bool here = i < static_cast<size_t>(app_.Race.NumViews);  // the game's players
      to.AIIndex = static_cast<int>(i), to.ViewIndex = to.Entry->SlotId = here ? static_cast<int>(i) : -1;
      to.Driver = here ? kDriver_Player : kDriver_Computer;
      if (here && !now.players.empty()) to.RaceRanking = std::max((i ? now.players[i - 1].standing : now.standing) - 1, 0);
      const Vec3 at = state ? state->board.offset * 100.0f : Vec3{0, 0, 1e7f}, velocity = state ? state->velocity * 100.0f : Vec3{};
      to.Position = t4Vector(at.x, at.y, at.z, 1.0f);
      to.Velocity = ThreeOf(velocity);
      to.MotionState = state && state->inAir ? MS_Air : MS_Ground;
    }
    HearAll(now, app_.Race);
  }

  // What the game's own race has him say (cBXAudio::StartEvent, cBoarder::handlePathEvent, the results), told from outside.
  void Announce(const SoundMoment& now) {
    sound::cBXAudio& audio = *gpBXAudio;
    cSoundBoarder* const me = &app_.Race.Riders[0];
    me->RaceRanking = std::clamp(now.place > 0 ? now.place : now.standing, 1, app_.AI.NumberOfRidersAllocated) - 1;
    if (!started_ && now.clock >= 0.0) started_ = true, SayEventStart(&audio);
    SayWaitingIntro(&audio);
    const bool fallen = now.rider.fallen && now.phase == RidePhase::Riding;
    if (fallen && !fell_ && !now.talkedOver) audio.SayWipeout(me);
    fell_ = fallen;
    if (now.event != EventKind::Race || now.talkedOver) return;
    if (placed_ < 0) placed_ = me->RaceRanking;
    if (!halfway_ && now.phase == RidePhase::Riding && now.done >= 0.5f) {
      halfway_ = true;
      audio.SayRankingChange(me, placed_, me->RaceRanking);
    }
    if (!finished_ && now.phase == RidePhase::Finished) {
      finished_ = true;
      int* const order = app_.GameData.Results.Order;  // this player at their place, everybody else around them
      for (int i = 0, other = 1; i < app_.AI.NumberOfRidersAllocated; ++i) order[i] = i == me->RaceRanking ? 0 : other++;
      app_.GameData.Results.Records[0].SumTick = static_cast<int>(std::min(now.clock, 36000.0) * 60.0);
      app_.GameData.Results.Records[0].NumFrags = 1;  // with it he says nothing about them, as nobody counts them here
      audio.SayResultsScreen();
    }
  }

  void Say(const Remark& r) {
    sound::cBXAudio& audio = *gpBXAudio;
    cSoundBoarder* const rider = &app_.Race.Riders[r.rider];
    cSoundBoarder* const other = r.other != r.rider && r.other < static_cast<size_t>(app_.AI.NumberOfRidersAllocated) ? &app_.Race.Riders[r.other] : nullptr;
    switch (r.kind) {
      case Remark::Kind::Hurt: audio.SayHurt(rider); break;
      case Remark::Kind::Spun: SayBumped(&audio, rider, 1); break;
      case Remark::Kind::Hits:
        if (other) PlayBumpSpeech(&audio, rider, other, 0, 0, 0);
        break;
      case Remark::Kind::IsHit:
        if (other) PlayBumpSpeech(&audio, other, rider, 0, 0, 1);
        break;
      case Remark::Kind::Passes:
      case Remark::Kind::IsPassed:
        if (other) SayToRider(&audio, rider, other);
        break;
      case Remark::Kind::LongJump:
        rider->AirPredictor.TotalAirTime = 10.0f;  // the other game has found it long enough
        audio.SayJumpRemark(rider, 0);
        break;
      case Remark::Kind::Glad: SayGoodReaction(&audio, rider, 0.0f); break;
      case Remark::Kind::Thrilled: SayGoodReaction(&audio, rider, 1.0f); break;
      case Remark::Kind::Sorry: SayBadReaction(&audio, rider); break;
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
  std::vector<int> speakers_;  // tRiderId, by the riders' numbers
  std::vector<bool> speaks_;
  const Announcer announcer_;
  bool started_ = false, halfway_ = false, finished_ = false, fell_ = false;  // what he has spoken of
  int placed_ = -1;  // where this player was as it began, from 0
  bool talks_ = false;   // he opens the event, or says something
  bool paused_ = false;
};

}  // namespace

std::unique_ptr<RiderVoices> LoadRiderVoices(const std::string& filesDir, std::span<const std::string> riders, Announcer announcer, std::string* error) {
  auto voices = std::make_unique<Voices>(filesDir, riders, std::move(announcer));
  if (!voices->Anybody() || !voices->Open(error)) return nullptr;
  return voices;
}

std::unique_ptr<RideSounds> LoadRaceSounds(const std::string& filesDir, std::string track, int venue, std::string* error) {
  auto sounds = std::make_unique<RaceSounds>(filesDir, std::move(track), venue);
  if (!sounds->Open(error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::tricky
