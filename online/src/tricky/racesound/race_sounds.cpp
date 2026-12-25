// SSX Tricky's sound system between SSX Online's race and its mixer: each step it is told how the riders are and what the ride's
// code asked of it (RideShow), as the game's own race would tell it. This file is ours.
#include "race_sounds.h"

#include "../hud/hudsounds.h"
#include "soundlib.h"
#include "ssxSpeech.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace ssx::online::tricky {
namespace sound {

cSoundAppMan* cSoundAppMan::TheAppMan = 0;

}  // namespace sound

namespace {

using namespace sound;

constexpr double kCountdown = 2.5;  // cCountdownHandler: 300 by 2 a tick, with a beep every 60
constexpr double kBeepEvery = 0.5;

class RaceSounds final : public RideSounds {
public:
  RaceSounds(const std::string& filesDir, std::string track, int venue) : library_(filesDir), track_(std::move(track)), venue_(venue) {}
  ~RaceSounds() override {
    if (owner_ == this) TearDown();
  }
  bool Open(std::string* error) { return library_.Open(error); }

  void Begin(audio::Stage& stage) override {
    if (owner_ && owner_ != this) owner_->TearDown();
    owner_ = this;
    library_.Reach(stage);
    begins_ = true;
    paused_ = false;
  }

  void Step(const SoundMoment& now, audio::Stage& stage) override {
    if (owner_ != this) return;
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
    if (owner_ != this || !gpBXAudio) return;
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
    if (owner_ != this || !gpBXAudio || paused == paused_) return;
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
    roster.Mode = now.event == EventKind::Slopestyle ? kGameModePracticeShowoff : kGameModePracticeRace;
    for (int i = 0; i < count; ++i) {
      const RiderState* state = i == 0 ? &now.rider : now.others[static_cast<size_t>(i - 1)];
      cSoundBoarder& to = app_.Race.Riders[i];
      tSoundEntry& entry = roster.Entries[i];
      to.Entry = &entry;
      to.AIIndex = i;
      to.ViewIndex = i == 0 ? 0 : -1;
      to.Driver = i == 0 ? kDriver_Player : kDriver_Computer;
      entry.SlotId = i == 0 ? 0 : -1;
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
      to.RaceRanking = std::clamp(s.ranking, 1, count), to.FinishTime = s.finishTime;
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
    if (now.place > 0) {  // as everybody else has it
      int* const order = app_.GameData.Results.Order;
      int* const to = order + std::min(now.place, count) - 1;
      int* const me = std::find(order, order + count, 0);
      if (me < to) std::rotate(me, me + 1, to + 1);
      else std::rotate(to, me, me + 1);
    }
    tSoundView& view = app_.Race.View;
    view.Boarder = Me();
    const Vec3 ahead = now.ear.Forward(), right = now.ear.Right(), up = Cross(right, ahead), from = now.ear.position * 100.0f;
    const auto as = [](Vec3 v) { return t3Vector(v.x, v.y, v.z); };
    view.View.Matrix = {as(right), as(up), as(ahead), as(from)};
    view.View.Position = t4Vector(from.x, from.y, from.z, 1.0f);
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

  void TearDown() {
    owner_ = nullptr;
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

  static RaceSounds* owner_;  // the copied code has room for one race

  SoundLibrary library_;
  cSoundAppMan app_;
  const std::string track_;
  const int venue_;
  bool begins_ = false, paused_ = false;
  bool counting_ = false, started_ = false;
  int beeps_ = 0;
};
RaceSounds* RaceSounds::owner_ = nullptr;

}  // namespace

std::unique_ptr<RideSounds> LoadRaceSounds(const std::string& filesDir, std::string track, int venue, std::string* error) {
  auto sounds = std::make_unique<RaceSounds>(filesDir, std::move(track), venue);
  if (!sounds->Open(error)) return nullptr;
  return sounds;
}

}  // namespace ssx::online::tricky
