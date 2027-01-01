#include "hud.h"

#include "hudoverlay.h"
#include "overlays.h"

#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/file.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <format>
#include <string_view>

namespace ssx::online::ssx1 {
namespace {

using online::HudChoice;
using online::HudKey;
using online::HudPlaced;
using online::HudQuad;
using online::HudView;

constexpr float kCentimetres = 100.0f;

// As the game has them, and the leaderboard: what is short of a whole one is left out.
int Hundredths(double seconds) { return static_cast<int>(std::isfinite(seconds) ? std::clamp(seconds, 0.0, 36000.0) * 100.0 + 1e-6 : 0.0); }

// UTF-8 as the game's 16-bit letters, no longer than `most`; what its font doesn't have it leaves out.
template <size_t kSize>
void Write(std::string_view text, unsigned short (&to)[kSize], size_t most = kSize - 1) {
  size_t n = 0;
  for (size_t i = 0; i < text.size() && n < std::min(most, kSize - 1);) {
    const u8 c = static_cast<u8>(text[i++]);
    u32 code = c < 0x80 ? c : c < 0xE0 ? c & 0x1F : c < 0xF0 ? c & 0x0F : c & 0x07;
    for (int more = c < 0xC0 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; more > 0 && i < text.size(); --more) code = code << 6 | (static_cast<u8>(text[i++]) & 0x3F);
    if (code != 0 && code < 0x10000) to[n++] = static_cast<unsigned short>(code);
  }
  to[n] = 0;
}

class RaceHud final : public online::Hud {
public:
  explicit RaceHud(const std::string& filesDir)
      : title_(platform::JoinPath(filesDir, "DATA/FONTS/HEMI.SFN"), 1.0f, 1.0f, pictures_), menu_(platform::JoinPath(filesDir, "DATA/FONTS/LOCALE.SFN"), 1.25f, 1.0f, pictures_) {}

  bool Load(const std::string& filesDir, std::string* error) {
    const auto fail = [&](const char* what) {
      if (error) *error = std::format("{} can't be read", what);
      return false;
    };
    if (!title_.Good()) return fail("DATA/FONTS/HEMI.SFN");
    if (!menu_.Good()) return fail("DATA/FONTS/LOCALE.SFN");
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/HUD.SSH"), bytes) || !games::common::ReadShapeFile(bytes, shapes)) return fail("DATA/TEXTURES/HUD.SSH");
    constexpr const char* kSheets[] = {"numb", "num2", "blay", "tlay", "trak", "bost"};
    int sheets[std::size(kSheets)] = {};
    for (size_t i = 0; i < std::size(kSheets); ++i) {
      const games::common::ShapeImage* shape = games::common::FindShape(shapes, kSheets[i]);
      if (!shape || shape->image.Empty()) return fail("DATA/TEXTURES/HUD.SSH");
      sheets[i] = static_cast<int>(pictures_.size());
      pictures_.push_back(shape->image);
      if (shape->storedAlpha) online::WidenAlpha(pictures_.back());
    }
    sheets_ = std::size(kSheets);
    for (const int sheet : sheets) {
      Image bright = pictures_[static_cast<size_t>(sheet)];
      const auto twice = [](std::span<u8> rgba) {
        for (size_t i = 0; i < rgba.size(); ++i) {
          if (i % 4 != 3) rgba[i] = static_cast<u8>(std::min(rgba[i] * 2, 255));
        }
      };
      twice(bright.rgba);
      ChangeDetail(bright, twice);
      pictures_.push_back(std::move(bright));
    }
    if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/LANG/AMERICAN.LOC"), bytes)) return fail("DATA/LANG/AMERICAN.LOC");
    app_ = std::make_unique<hud::cHUDAppMan>(title_, menu_);
    app_->enter();
    hud::setupPictures(sheets[0], sheets[1], sheets[2], sheets[3], sheets[4], sheets[5], -1, -1, -1);  // without the lessons' three
    app_->Texts.resize(hud::kNumTextIds);
    for (u32 id = 0; id < hud::kNumTextIds; ++id) {
      std::vector<unsigned short>& to = app_->Texts[id];
      const std::u16string from = ea::LanguageText(bytes, id);
      for (size_t i = 0; i < from.size() && to.size() < static_cast<size_t>(hud::kLongestText); ++i) {
        if (from[i] != u'%') to.push_back(from[i]);  // the game formats some of them
      }
      to.push_back(0);
    }
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  bool ShowsResults() const override { return true; }
  bool ResultsUp() const override { return results_ != nullptr; }

  void Begin() override {
    app_->enter();
    hud_.reset(), finish_.reset(), results_.reset();
    countdown_ = std::make_unique<hud::cCountdownOverlay>();
    counting_ = false;
    lastNumber_ = 0;
    sinceFinish_ = sinceWatching_ = 0;
    pressed_ = 0;
    choice_ = HudChoice::None;
    app_->Audio.Heard.clear();
  }

  void Press(HudKey key) override {
    switch (key) {
      case HudKey::Up: pressed_ |= hud::PAD_UP; break;
      case HudKey::Down: pressed_ |= hud::PAD_DOWN; break;
      case HudKey::Accept: pressed_ |= hud::PAD_X; break;
      default: break;
    }
  }
  HudChoice TakeChoice() override { return std::exchange(choice_, HudChoice::None); }
  void TakeSounds(std::vector<i32>& out) override {
    out.insert(out.end(), app_->Audio.Heard.begin(), app_->Audio.Heard.end());
    app_->Audio.Heard.clear();
  }

  // The game draws once for each of its updates and works some of what moves out as it draws, so both are done here; a picture
  // shows what the last step left.
  void Step(const HudView& v) override {
    if (!countdown_) Begin();
    app_->enter();
    app_->Margin = std::max(v.width - 640.0f, 0.0f) * 0.5f;
    app_->Pressed = std::exchange(pressed_, 0u);
    app_->Graphics.Quads.clear();
    Tell(v);
    const bool finished = v.phase == RidePhase::Finished;
    if (!finished) {
      sinceFinish_ = 0, finish_.reset(), results_.reset();
      Riding(v);
    } else {
      ++sinceFinish_;
      const auto* own = ShowOf(v.own ? v.own : v.details);
      // The game waits until somebody has stood behind the line for a while (cEndRaceHandler), here for no longer than this.
      constexpr int kWaits = 300, kShows = 180;
      if (!results_ && (sinceFinish_ < kShows || (sinceFinish_ < kWaits && own && !own->waited)) && !v.watching) Finish(v), Gap(v);
      else if (v.watching) Watching(v);
      else Results(v);
    }
    if (!v.watching) sinceWatching_ = 0;
    Lines(v);
    quads_ = std::exchange(app_->Graphics.Quads, {});
    std::stable_sort(quads_.begin(), quads_.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
  }

  void SetLook(std::span<const std::string> on) override {
    fonts_ = ea::ChosenFonts(on);
    bright_ = std::ranges::find(on, "bright_hud") != on.end();
  }
  void Draw(const HudView&, std::vector<HudQuad>& out) const override {
    for (const HudQuad& quad : quads_) {
      HudQuad& q = out.emplace_back(quad);
      bool letter = false;
      for (const ea::Letters* l : {&title_, &menu_}) {
        if (quad.picture != l->Picture()) continue;
        letter = true;
        q.picture = l->Picture(fonts_);
      }
      if (!bright_ || quad.picture < 0 || quad.shape != HudQuad::Shape::Picture) continue;
      // portBrighten (render/2drender.cpp): twice as bright. Letters are white and drawn at half of that; a picture has a copy
      // of its own that is.
      if (letter) q.colour = Color(std::min(q.colour.r * 2.0f, 1.0f), std::min(q.colour.g * 2.0f, 1.0f), std::min(q.colour.b * 2.0f, 1.0f), q.colour.a);
      else q.picture += static_cast<i32>(sheets_);
    }
  }
  bool Name(std::string_view name, Vec2 at, float height, std::vector<HudQuad>& out) const override {
    unsigned short wide[hud::kTextSize];
    Write(name, wide, hud::kLongestText);
    const std::u16string text(std::begin(wide), std::find(std::begin(wide), std::end(wide), 0));
    const ea::Letters* const font = title_.Good() && title_.Has(text) ? &title_ : menu_.Good() && menu_.Has(text) ? &menu_ : nullptr;  // as its numbers are
    if (text.empty() || !font) return false;
    const float scale = height / std::max(font->Height(), 1.0f), shadow = height * 0.07f;
    const Vec2 corner(at.x - font->Width(text, scale) * 0.5f, at.y - height);
    const size_t first = out.size();
    font->Line(text, corner + Vec2(shadow, shadow), scale, Color(0, 0, 0, 0.6f), out);
    font->Line(text, corner, scale, Color(1, 1, 1, 1), out);
    for (size_t i = first; i < out.size(); ++i) out[i].picture = font->Picture(fonts_);
    return true;
  }

private:
  static const RideShow* ShowOf(const std::shared_ptr<const online::RideDetails>& details) {
    return details && std::string_view(details->GameId()) == "ssx" ? static_cast<const RideShow*>(details.get()) : nullptr;  // its style makes no others
  }

  template <typename Overlay>
  void Show(Overlay& overlay) {
    app_->Graphics.SetDrawLayer(4);  // cOverlayMan::render
    overlay.renderBack();
    app_->Graphics.SetDrawLayer(9);
    overlay.renderFront();
  }

  // What the game's code finds out about the race and the riders.
  void Tell(const HudView& v) {
    hud::cHUDAppMan& a = *app_;
    const bool showoff = v.event == online::EventKind::Slopestyle, down = online::GoesByPoints(v.event), finished = v.phase == RidePhase::Finished && !v.watching;
    const RideShow* show = ShowOf(v.details);
    const double left = std::max(v.limit - v.clock, 0.0);
    a.AI.CurrentAIState = v.starts && v.clock < 0.0 ? ride::AIS_Countdown : ride::AIS_Race;
    a.AI.EventTimer = static_cast<float>(v.clock < 0.0 ? (v.starts ? std::max(v.clock, -1e4) * 120.0 : 0.0) : down ? (v.limit >= 0.0 ? left : v.clock) : v.time);
    a.AI.NumberOfRidersAllocated = static_cast<int>(std::min(v.others.size() + 1, static_cast<size_t>(hud::kMaxHUDRiders)));
    a.GameData.IsMetric = v.metric, a.GameData.IsNewRecord = v.bestNow;
    hud::tHUDRoster& roster = a.GameData.Roster;
    roster.Mode = showoff ? ride::kGameModePracticeShowoff : v.event == online::EventKind::Freeride ? ride::kGameModePracticeFreeride
                  : v.event == online::EventKind::Knockdown ? ride::kGameModePracticeKnockdown
                  : v.event == online::EventKind::TimeChallenge && v.others.empty() ? ride::kGameModePracticeTimedRace : ride::kGameModePracticeRace;
    roster.NoPoints = v.event == online::EventKind::TimeChallenge;
    roster.Track = show ? show->venue : ride::kVenueNone;
    roster.Laps = show && show->marks ? std::clamp(show->marks->laps, 1, 99) : 1;
    roster.NumPlayers = a.AI.NumberOfRidersAllocated;
    Write(v.course, a.GameData.CourseName, hud::kLongestText);

    hud::cHUDBoarder& me = a.Race.Riders[0];
    const auto metres = [](float m) { return std::isfinite(m) ? std::clamp(m, -1e6f, 1e6f) * kCentimetres : 0.0f; };
    me.DistanceLeft = show ? show->left : metres(v.length - v.distance);
    me.TotalPathDistance = show ? show->whole : metres(v.length);
    me.Speed = metres(v.speed);
    me.RaceRanking = std::clamp(v.place, 1, hud::kMaxHUDRiders) - 1;
    me.RaceTime = Hundredths(v.clock < 0.0 ? (v.event == online::EventKind::Knockdown ? std::max(v.limit, 0.0) : 0.0) : down && v.limit >= 0.0 ? left : v.time);
    me.FinishTime = -1;
    if (finished) {
      const auto mine = std::find_if(v.standings.begin(), v.standings.end(), [](const HudPlaced& p) { return p.me; });
      me.FinishTime = mine != v.standings.end() && mine->out ? 0 : std::max(Hundredths(v.time), 1);
    } else if (v.watching && v.through) {
      me.FinishTime = std::max(Hundredths(v.time), 1);
    }
    if (v.event == online::EventKind::Knockdown && v.limit >= 0.0 && me.FinishTime > 0) me.FinishTime = std::max(Hundredths(v.limit - v.time), 1);  // what was left stands
    if (show) {
      me.RiderMetrix = show->score;
      AtCheckpoint(v, me.RiderMetrix);
      me.Stats = StatsOf(show->score);
      me.ControlState = show->control;
      me.SurfaceType = show->surface;
      me.BoostPowerBar = show->boost;
      me.IsRidingFakie = show->fakie;
      me.HasWaited = show->waited;
    }
    roster.Players[0].Rider = 0, roster.Players[0].Goofy = show && show->goofy;
    for (int i = 1; i < a.AI.NumberOfRidersAllocated; ++i) {
      a.Race.Riders[i].DistanceLeft = me.DistanceLeft + metres(v.distance - v.others[static_cast<size_t>(i) - 1]);
      roster.Players[i].Rider = -1;
    }
  }

  // The run's totals lie in the scoring as the results have them.
  static ride::tRiderResult StatsOf(const ride::cRiderMetrix& score) {
    ride::tRiderResult out;
    static_assert(offsetof(ride::cRiderMetrix, TotalPoints) - offsetof(ride::cRiderMetrix, SpinDegs) == offsetof(ride::tRiderResult, Score));
    std::memcpy(&out, &score.SpinDegs, sizeof(out));
    return out;
  }

  // How far ahead or behind somebody is at a checkpoint is shown in a time challenge alone, as in SSX Tricky's display: the project's
  // owner wants it so (the decomp has it in a race).
  void AtCheckpoint(const HudView& v, ride::cRiderMetrix& score) {
    bool there = false;
    for (auto& event : score.Messages) {
      if (event.Type != ride::kHFX_CheckpointLead) continue;
      if (v.event != online::EventKind::TimeChallenge || (!v.behind && v.others.empty())) {
        event.Type = 0;
        continue;
      }
      // What it was as they came by, not as it goes on.
      if (!there && (!atCheckpoint_ || event.Time < atCheckpoint_->since)) atCheckpoint_ = Passed{0.0f, v.behind};
      atCheckpoint_->since = event.Time, there = true;
      if (atCheckpoint_->behind) event.Value = -static_cast<int>(std::lround(std::clamp(*atCheckpoint_->behind, -5999.0, 5999.0) * 100.0));
    }
    if (!there) atCheckpoint_.reset();
  }

  // The display is laid out for the course, the event and how many there are, once that is known.
  void Riding(const HudView& v) {
    if (!hud_) Lay(v);
    hud_->updateOverlay();
    Show(*hud_);
    TimeLeft(v);
    Knocked(v);
    Gap(v);
    ToBeat(v);
    // cCountdownHandler: from 5 on, with a beep for each.
    constexpr float kCountsFrom = -300.0f;
    if (v.starts && !counting_ && v.clock < 0.0 && app_->AI.EventTimer > kCountsFrom) counting_ = true, countdown_->onShow(-1);
    if (!counting_) return;
    countdown_->updateOverlay();
    if (countdown_->GoFrames < 0) {
      counting_ = false;
      return;
    }
    if (countdown_->Number != lastNumber_ && lastNumber_ > 0 && countdown_->Number > 0) app_->Audio.CountdownBeep();
    lastNumber_ = countdown_->Number;
    Show(*countdown_);
  }

  void Lay(const HudView& v) {
    const RideShow* show = ShowOf(v.details);
    hud::cHUDPaths& paths = app_->Paths;
    paths = {};
    paths.Main.BaseDistanceLeft = std::max(v.length, 0.0f) * kCentimetres;
    if (show && show->marks) {
      paths.Main.BaseDistanceLeft = show->marks->length;
      for (const PathMarks::Path& p : show->marks->paths) {
        auto& events = paths.Events.emplace_back();
        for (const PathMarks::Mark& m : p.marks) events.push_back({static_cast<ride::tPathEventType>(m.type), 0, m.at, m.at});
        paths.TrackPaths.push_back({p.left, static_cast<int>(events.size()), nullptr});
      }
      for (size_t i = 0; i < paths.Events.size(); ++i) paths.TrackPaths[i].Events = paths.Events[i].data();
      paths.NumTrackPaths = static_cast<int>(paths.TrackPaths.size());
    }
    hud_ = std::make_unique<hud::cHUDOverlay>();
  }

  void Finish(const HudView& v) {
    if (!hud_) Lay(v);
    const bool medals = v.event == online::EventKind::Slopestyle && hud_->MedalScores[0] > 0;
    app_->GameData.MedalPoints = medals ? hud_->MedalScores : nullptr;
    if (!finish_) finish_ = std::make_unique<hud::cPopFinishOverlay>(), finish_->onShow(0);
    hud_->updateOverlay();
    Show(*hud_);
    finish_->updateOverlay();
    Show(*finish_);
  }

  void Results(const HudView& v) {
    hud::cHUDAppMan& a = *app_;
    hud::cHUDGameData& data = a.GameData;
    if (!hud_) Lay(v);
    const RideShow* own = ShowOf(v.own ? v.own : v.details);
    hud::tHUDRoster& roster = data.Roster;
    roster.NumPlayers = static_cast<int>(std::clamp(v.standings.size(), size_t{1}, static_cast<size_t>(hud::kMaxHUDRiders)));
    data.MedalPoints = v.event == online::EventKind::Slopestyle && roster.NumPlayers == 1 && hud_->MedalScores[0] > 0 ? hud_->MedalScores : nullptr;
    hud::tHUDResults& r = data.Results;
    size_t mine = 0;
    for (int i = 0; i < roster.NumPlayers; ++i) {
      hud::tHUDPlayer& entry = roster.Players[i];
      r.Places[i] = i, r.Ranks[i] = i + 1, r.Times[i] = -1, r.Points[i] = 0;
      entry = {};
      if (static_cast<size_t>(i) >= v.standings.size()) continue;
      const HudPlaced& p = v.standings[static_cast<size_t>(i)];
      if (p.me) mine = static_cast<size_t>(i);
      entry.Rider = p.me ? 0 : -1;
      Write(p.name, entry.Name, hud::kLongestText);
      r.Times[i] = p.out || !p.here ? hud::kDidNotFinishTime : p.time ? Hundredths(*p.time) : -1;
      r.Points[i] = v.event == online::EventKind::Knockdown ? static_cast<int>(p.points) : static_cast<int>(std::min<u32>(p.points, 99999999));
    }
    // Of more than the table holds, the last row is this player's.
    if (constexpr size_t kLast = hud::cResultsOverlay::kMostResults - 1; mine > kLast) r.Places[kLast] = static_cast<int>(mine), r.Ranks[kLast] = static_cast<int>(mine) + 1;
    if (own) r.Stats = StatsOf(own->score);

    const bool first = !results_;
    if (first) results_ = std::make_unique<hud::cRaceResultsOverlay>();
    results_->OffersRestart = v.offersAgain, results_->CanRestart = v.canAgain;
    if (first) {
      results_->onShow(-1);
    } else {
      results_->setup();  // as somebody else may have finished by now
    }
    if (own) {
      char name[256] = {};
      ride::tTrickNameDef trick;
      static_assert(sizeof(trick) == sizeof(own->score.BestTrick));
      std::memcpy(&trick, &own->score.BestTrick, sizeof(trick));
      ride::gGenTrickName(name, &trick);
      Write(name, results_->TrickName);
    }
    Write(v.status, results_->Message, hud::kLongestText);
    if (roster.NumPlayers > 1 || v.event != online::EventKind::Slopestyle) results_->MessageY = 390.0f;
    results_->updateOverlay();
    switch (std::exchange(results_->Chosen, -1)) {
      case hud::RESULTS_CONTINUE: choice_ = HudChoice::Lobby; break;
      case hud::RESULTS_RESTART: choice_ = HudChoice::Again; break;
      case hud::RESULTS_QUIT: choice_ = HudChoice::Leave; break;
      default: break;
    }
    Show(*results_);
  }

  // The race of whom the player watches: their display, and who is how far, which the game has nothing for.
  void Watching(const HudView& v) {
    if (!hud_) Lay(v);
    if (sinceWatching_++ == 0) hud_->findTrackMarkers();
    results_.reset();
    hud_->updateOverlay();
    Show(*hud_);

    hud::cHUDAppMan& a = *app_;
    constexpr float kLeft = 122.0f, kTop = 24.0f, kRow = 17.0f, kWidth = 210.0f, kSize = 0.8f;
    constexpr size_t kMostRows = 8;
    const size_t rows = std::min(v.standings.size(), kMostRows);
    const float left = kLeft - a.Margin;
    const auto line = [&](std::string_view text, float x, float y, float room, bool right, const hud::tARGB& colour) {
      unsigned short wide[hud::kTextSize];
      Write(text, wide, hud::kLongestText);
      const float width = static_cast<float>(a.Menu.textExtent(wide, nullptr, kSize)), size = width > room ? kSize * room / width : kSize;
      a.Shapes.setColour(colour);
      a.Menu.textShadowed(size, right ? x - std::min(width, room) : x, y, wide);
    };
    if (!v.through) TimeLeft(v, a.Margin >= 60.0f ? 60.0f : kTop + kRow * static_cast<float>(rows + 1) + 14.0f);  // below the table where it reaches the middle
    a.Graphics.SetDrawLayer(hud::HUD_LAYER_PICTURES);
    a.Shapes.setColour(0.45f, 0.1f, 0.1f, 0.1f);
    a.Shapes.drawRect(left - 8.0f, kTop - 5.0f, kWidth + 16.0f, kRow * static_cast<float>(rows + 1) + 10.0f);
    a.Graphics.SetDrawLayer(hud::HUD_LAYER_TEXT + 1);
    const bool knocked = v.event == online::EventKind::Knockdown;  // hits and falls, a column for each
    constexpr float kKnocks = 40.0f;
    if (knocked) line("Hits", left + kWidth - kKnocks, kTop, kKnocks - 4.0f, true, hud::kWhite), line("Falls", left + kWidth, kTop, kKnocks - 4.0f, true, hud::kWhite);
    const auto seen = std::find_if(v.standings.begin(), v.standings.end(), [](const HudPlaced& p) { return p.watched; });
    if (seen != v.standings.end()) line("Watching " + seen->name, left, kTop, knocked ? kWidth - 2.0f * kKnocks - 4.0f : kWidth, false, hud::kYellow);
    // Down to the one who is watched, if there are more than fit.
    const size_t shown = seen == v.standings.end() ? 0 : static_cast<size_t>(seen - v.standings.begin()), first = shown >= rows ? shown + 1 - rows : 0;
    for (size_t i = 0; i < rows; ++i) {
      const HudPlaced& p = v.standings[first + i];
      const float y = kTop + kRow * static_cast<float>(i + 1);
      const hud::tARGB colour = p.watched ? hud::kYellow : p.me ? hud::tARGB(1.0f, 0.6f, 0.8f, 1.0f) : hud::kWhite;
      const int time = p.time ? Hundredths(*p.time) : 0;
      const std::string result = !p.here ? "Left" : p.out ? "DNF" : v.event == online::EventKind::Slopestyle ? std::to_string(p.points)
                                 : knocked ? std::to_string(online::Knocks::Of(p.points).falls) : p.time ? std::format("{}:{:02}.{:02}", time / 6000, time / 100 % 60, time % 100)
                                 : std::format("{} m", static_cast<int>(std::clamp(std::isfinite(p.left) ? p.left : 0.0f, 0.0f, 1e6f) + 0.5f));
      line(std::to_string(first + i + 1), left, y, 20.0f, false, colour);
      line(p.name, left + 24.0f, y, kWidth - 24.0f - (knocked ? 2.0f * kKnocks + 4.0f : 66.0f), false, colour);
      if (knocked && p.here && !p.out) line(std::to_string(online::Knocks::Of(p.points).hits), left + kWidth - kKnocks, y, kKnocks - 4.0f, true, colour);
      line(result, left + kWidth, y, 62.0f, true, colour);
      if (p.here && !p.out) {  // how far down they are
        const float at = left + 24.0f, all = kWidth - 24.0f, under = y + kRow - 3.5f;
        a.Shapes.setColour(0.5f, 0.0f, 0.0f, 0.0f);
        a.Shapes.drawRect(at, under, all, 1.8f);
        a.Shapes.setColour(colour);
        if (const float done = v.Done(p); done > 0.0f) a.Shapes.drawRect(at, under, all * done, 1.8f);
      }
    }
    if (!v.camera.empty()) line(v.camera, 620.0f + a.Margin, 60.0f, 200.0f, true, hud::kWhite);
  }

  // Somebody is through: how long the others have. The game waits for everybody, so it has nothing for this; the last ten
  // seconds are counted as a showoff's are.
  void TimeLeft(const HudView& v, float y = 60.0f) {
    if (v.endsIn < 0.0 || !std::isfinite(v.endsIn)) return;
    const int seconds = static_cast<int>(std::floor(std::min(v.endsIn, 3599.0)));
    unsigned short text[hud::kTextSize];
    Write(std::format("Time left {}:{:02}", seconds / 60, seconds % 60), text);
    app_->Graphics.SetDrawLayer(19);
    app_->Shapes.setColour(hud::kWhite);
    Centred(1.0f, y, text);
  }

  // The game counts the hits and falls, but shows them only with the results: this player, who is before them and who is after.
  void Knocked(const HudView& v) {
    if (v.event != online::EventKind::Knockdown || v.standings.empty()) return;
    hud::cHUDAppMan& a = *app_;
    constexpr float kLeft = 122.0f, kTop = 24.0f, kRow = 17.0f, kWidth = 230.0f, kSize = 0.8f, kNumber = 38.0f;
    constexpr size_t kMostRows = 3;
    const float left = kLeft - a.Margin, right = left + kWidth;  // where it is while watching somebody
    const size_t rows = std::min(v.standings.size(), kMostRows);
    const size_t mine = static_cast<size_t>(std::find_if(v.standings.begin(), v.standings.end(), [](const HudPlaced& p) { return p.me; }) - v.standings.begin());
    const size_t first = std::min(mine > 0 ? mine - 1 : 0, v.standings.size() - rows);
    const auto line = [&](std::string_view text, float x, float y, float room, bool ends, const hud::tARGB& colour) {
      unsigned short wide[hud::kTextSize];
      Write(text, wide, hud::kLongestText);
      const float width = static_cast<float>(a.Menu.textExtent(wide, nullptr, kSize)), size = width > room ? kSize * room / width : kSize;
      a.Shapes.setColour(colour);
      a.Menu.textShadowed(size, ends ? x - std::min(width, room) : x, y, wide);
    };
    a.Graphics.SetDrawLayer(hud::HUD_LAYER_PICTURES);
    a.Shapes.setColour(0.45f, 0.1f, 0.1f, 0.1f);
    a.Shapes.drawRect(left - 8.0f, kTop - 5.0f, kWidth + 16.0f, kRow * static_cast<float>(rows + 1) + 8.0f);
    a.Graphics.SetDrawLayer(hud::HUD_LAYER_TEXT + 1);
    line("Hits", right - kNumber - 8.0f, kTop, kNumber, true, hud::kWhite);
    line("Falls", right, kTop, kNumber, true, hud::kWhite);
    for (size_t i = 0; i < rows; ++i) {
      const HudPlaced& p = v.standings[first + i];
      const float y = kTop + kRow * static_cast<float>(i + 1);
      const hud::tARGB colour = p.me ? hud::kYellow : hud::kWhite;
      const online::Knocks knocks = online::Knocks::Of(p.points);
      line(std::to_string(first + i + 1), left, y, 20.0f, false, colour);
      line(p.name, left + 24.0f, y, kWidth - 24.0f - 2.0f * kNumber - 16.0f, false, colour);
      line(p.here ? std::to_string(knocks.hits) : "Left", right - kNumber - 8.0f, y, kNumber, true, colour);
      if (p.here) line(std::to_string(knocks.falls), right, y, kNumber, true, colour);
    }
  }

  void Centred(float scale, float y, const unsigned short* text) { app_->Menu.textShadowed(scale, 320.0f - static_cast<float>(app_->Menu.textExtent(text, nullptr, scale)) * 0.5f, y, text); }

  // What is left of the time to beat, under the clock's height in the middle, green and then red: SSX Tricky's way (cHUDOverlay), as
  // this game has none.
  void ToBeat(const HudView& v) {
    if (v.toBeat <= 0.0 || v.watching || v.phase != RidePhase::Riding) return;
    const double left = v.LeftToBeat();
    const int hundredths = static_cast<int>(std::min(std::abs(left), 5999.0) * 100.0);
    const std::string time = std::format("{}{}:{:02}.{:02}", left < 0.0 ? "-" : "", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    unsigned short text[hud::kTextSize], steady[hud::kTextSize];
    Write(time, text), Write(std::string_view("0:00.00"), steady);
    app_->Graphics.SetDrawLayer(19);
    app_->Shapes.setColour(1.0f, left > 0.0 ? 0.6f : 2.0f, left > 0.0 ? 2.0f : 0.6f, 0.5f);  // twice as bright as the letters, which are grey
    // From where it always begins, so that it stands still.
    app_->Menu.textShadowed(1.3f, 320.0f - static_cast<float>(app_->Menu.textExtent(steady, nullptr, 1.3f)) * 0.5f, 100.0f, text);
  }

  // To the ghost, which the game has none of: right of the race's time, and at the finish above.
  void Gap(const HudView& v) {
    if (v.gap.empty()) return;
    unsigned short text[hud::kTextSize];
    Write(v.gap, text);
    app_->Graphics.SetDrawLayer(19);
    app_->Shapes.setColour(1.0f, v.ahead ? 0.8f : 2.0f, v.ahead ? 2.0f : 0.8f, 0.7f);  // twice as bright as the letters, which are grey
    if (results_ || finish_) Centred(1.1f, 86.0f, text);
    else if (hud_ && hud_->TimeScale > 0.0f) app_->Menu.textShadowed(hud_->TimeScale * 0.8f, hud_->TimeEnd + 12.0f, hud_->TimeTop, text);
  }

  void Lines(const HudView& v) {
    if (results_ || v.lines.empty()) return;
    app_->Graphics.SetDrawLayer(19);
    app_->Shapes.setColour(hud::kWhite);
    float y = 455.0f - 18.0f * static_cast<float>(v.lines.size());
    for (const std::string& line : v.lines) {
      unsigned short text[hud::kTextSize];
      Write(line, text);
      Centred(1.0f, y += 18.0f, text);
    }
  }

  std::vector<Image> pictures_;
  ea::Letters title_, menu_;
  std::unique_ptr<hud::cHUDAppMan> app_;
  std::unique_ptr<hud::cHUDOverlay> hud_;
  std::unique_ptr<hud::cCountdownOverlay> countdown_;
  std::unique_ptr<hud::cPopFinishOverlay> finish_;
  std::unique_ptr<hud::cRaceResultsOverlay> results_;
  struct Passed {
    float since;
    std::optional<double> behind;
  };
  std::optional<Passed> atCheckpoint_;
  bool counting_ = false;
  int lastNumber_ = 0;
  int sinceFinish_ = 0, sinceWatching_ = 0;  // steps
  unsigned pressed_ = 0;
  HudChoice choice_ = HudChoice::None;
  std::vector<HudQuad> quads_;
  ea::Fonts fonts_ = ea::Fonts::Vectorized;
  bool bright_ = false;
  size_t sheets_ = 0;  // how many pictures there are; as many brighter ones come after them
};

}  // namespace

std::unique_ptr<online::Hud> MakeHud(const std::string& filesDir, std::string* error) {
  auto hud = std::make_unique<RaceHud>(filesDir);
  if (!hud->Load(filesDir, error)) return nullptr;
  return hud;
}

}  // namespace ssx::online::ssx1
