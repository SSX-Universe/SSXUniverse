// SSX 3's race display. What is shown, where, when and how it moves is the game's own code (cOVStateHUD1P, in
// game/fe/ovstatehud.cpp). Here are the files it is made of, read and checked first as the game trusts them, how a race is
// told to it. After the finish come the game's overlays, in the same way: the time and the place, then the standings with
// what can be done next (game/fe/ovstateeventresults.cpp, shown by the game's ui/). Without those, a few words of ours say it.
#include "hud.h"

#include "../ea/fonts.h"

#include "bytes.h"
#include "program.h"
#include "screens.h"
#include "show.h"
#include "ui_files.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/events.h"

#include "bx/hashname.h"
#include "confman/cmfe.h"
#include "confman/cfm_sav.h"
#include "fe/fesound.h"
#include "fe/ovstateeventresults.h"
#include "fe/ovstatehud.h"
#include "ui/uiinput.h"
#include "visualfx/splashfx.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <format>
#include <map>
#include <utility>

namespace ssx::online::ssx3 {
namespace {

using online::HudQuad;
using online::HudView;

constexpr u32 kLayoutAt = 0x4768B0, kPlacesAt = 0x477F30, kEventsAt = 0x478078;  // in SLUS-207.72's memory

// Where everything is on the screen (gHUD1P and its like).
bool ReadLayout(std::span<const u8> program, game::tHUDLayout& out) {
  using Def = game::cOVStateHUD1P::tHUDDef;
  static_assert(sizeof(Def) == 0x24 && std::endian::native == std::endian::little);
  const Bytes d(program);
  const auto read = [&](u32 address, auto& table) {
    const size_t at = InProgram(d, address, sizeof(table));
    if (at != 0) std::memcpy(&table, program.data() + at, sizeof(table));
    return at != 0;
  };
  if (!read(kLayoutAt, out.HUD1P) || !read(kPlacesAt, out.Places) || !read(kEventsAt, out.EventHUDElem)) return false;
  const auto fits = [](const Def& e) {
    const auto within = [](float v, float most) { return v >= 0.0f && v <= most; };
    return std::abs(e.px) <= 2000 && std::abs(e.py) <= 2000 && std::abs(e.sx) <= 2000 && std::abs(e.sy) <= 2000 && within(e.xx, 20.0f) && within(e.xy, 20.0f) &&
           within(e.a, 1.0f) && within(e.r, 1.0f) && within(e.g, 1.0f) && within(e.b, 1.0f) && e.layer >= 0;
  };
  return std::all_of(std::begin(out.HUD1P), std::end(out.HUD1P), fits) && std::all_of(std::begin(out.Places), std::end(out.Places), fits);
}

void Write(std::string_view text, unsigned short* to, size_t size) {
  size_t n = 0;
  for (const char c : Plain(text)) {
    if (n + 1 < size) to[n++] = static_cast<unsigned char>(c);
  }
  to[n] = 0;
}

// cBECharacterInterface::getShortNameByCharacter, as the standings have them.
std::string_view ShortName(std::string_view name) {
  for (const games::ssx3::EventCharacter& c : games::ssx3::EventCharacters()) {
    if (name == c.name) return c.exeName;
  }
  return name;
}

// What was pressed since the last step, as the first of the two pads that the game asks.
class Presses final : public game::cUIInput {
public:
  void Press(online::HudKey key) {
    if (key != online::HudKey::Back) down_[static_cast<size_t>(key)] = true;  // its screens have no way back
  }
  void Clear() { down_ = {}; }
  bool getState(char key) const override { return key >= 0 && key < 4 && down_[static_cast<size_t>(key)]; }  // up, down, left, right
  bool isNext() const override { return down_[static_cast<size_t>(online::HudKey::Accept)]; }
  bool keyPressed() const override { return std::find(down_.begin(), down_.end(), true) != down_.end(); }
  bool isActive() override { return getPadNum() == 0; }

private:
  std::array<bool, 5> down_{};
};

class RaceHud final : public online::Hud {
public:
  const std::vector<Image>& Pictures() const override { return pictures_; }

  bool Load(const HudFiles& files, std::string* error) {
    const auto fail = [&](const char* why) {
      if (error) *error = why;
      return false;
    };
    game::cHUDWorld& w = *world_;
    if (!ReadFont(files.hudFont, numbers_, pictures_) || !ReadFont(files.textFont, text_, pictures_)) return fail("a font of its HUD can't be read");
    for (const auto* font : {&files.hudFont, &files.textFont}) pictures_.push_back(SharpLetters(*font));
    pictures_.push_back(files.hudOutlines.empty() ? Image() : SharpLetters(files.hudFont, files.hudOutlines));
    pictures_.push_back(files.textOutlines.empty() ? Image() : SharpLetters(files.textFont, files.textOutlines));
    if (!ReadLayout(files.program, *layout_)) return fail("where its HUD goes can't be read from the game's program");
    w.HUDFont = &numbers_, w.FEFont = &text_, w.Layout = layout_.get();

    std::vector<games::common::ShapeImage> sheets;
    if (!Unpacked(files.textures, [&](std::span<const u8> bytes) { return games::common::ReadShapeFile(bytes, sheets); })) return fail("the pictures of its HUD can't be read");
    if (std::vector<games::common::ShapeImage> effects; !files.effects.empty() && games::common::ReadShapeFile(files.effects, effects)) {
      if (const games::common::ShapeImage* shape = games::common::FindShape(effects, "part"); shape && !shape->image.Empty()) w.GlowTexture = Add(*shape);
    }
    // The drops' and ice crystals' (effect textures 0x42 and 0x43).
    if (std::vector<games::common::ShapeImage> lens; !files.lens.empty() && games::common::ReadShapeFile(files.lens, lens)) {
      for (const auto& [name, texture] : {std::pair{"ices", &w.DropTexture}, std::pair{"icel", &w.CrystalTexture}}) {
        if (const games::common::ShapeImage* shape = games::common::FindShape(lens, name); shape && !shape->image.Empty()) *texture = Add(*shape);
      }
    }
    if (!Unpacked(files.layout, [&](std::span<const u8> bytes) { return ReadElements(bytes, sheets); })) return fail("the layout of its HUD is damaged");
    Begin();
    if (w.UI.mTextureBank.Missing) return fail("a picture of its HUD is missing");
    if (results_ && files.words) {
      locale_.Read(*files.words);
      for (const char* name : {"kT_cmnRaceCaps", "kT_OVRCMNMultiPlayResults", "kT_OVRCMNQuickPlayResults", "kT_OVRCMNTime", "kT_OVRCMNScore", "kT_OVRCMNTimeLeft", "kT_OVRCMNWaitPlayer", "kT_cmnSlopeCaps", "kT_cmnBigAirCaps", "kT_cmnPipeCaps", "kT_EventPk1Race", "kT_EventPk2Race", "kT_EventAllPeakRace", "kT_EventPk1Jam", "kT_EventPk2Jam", "kT_EventAllPeakJam", "kT_OVRCMNCongratP1", "kT_OVRCongratulationsGold",
                               "kT_OVRCongratulationsSilver", "kT_OVRCongratulationsBronze", "kT_OVRHELPSorryLose", "kT_BTNRestart", "kT_BTNQuit"}) {
        locale_.getStringByHash(game::GetHashValue32(name));
      }
      for (const game::tUIScreenData& screen : w.UI.Screens) locale_.Remember(screen.mData);
      locale_.getStringByHash(0x0EEA5FD5);  // a record
      locale_.Done();
    }
    return true;
  }

  bool ShowsResults() const override { return results_; }
  bool ResultsUp() const override { return standingsUp_; }
  // Until just before the game's own finish screen goes away by itself, so that the standings don't come up in between.
  bool FinishUp() const override { return results_ && sinceFinish_ > 0 && !standingsDue_ && !standingsUp_ && sinceFinish_ < kFinishShows + kFinishScreen; }
  void Press(online::HudKey key) override { presses_.Press(key); }
  online::HudChoice TakeChoice() override {
    const int chosen = std::exchange(world_->Chosen, 0);
    switch (chosen) {
      case game::kOVOPTION_RESTART: return online::HudChoice::Again;
      case game::kOVOPTION_LOBBY: return online::HudChoice::Lobby;
      case game::kOVOPTION_QUIT: return online::HudChoice::Leave;
      default: return online::HudChoice::None;
    }
  }
  void TakeSounds(std::vector<i32>& out) override {
    out.insert(out.end(), world_->MenuSounds.begin(), world_->MenuSounds.end());
    world_->MenuSounds.clear();
  }

  void Begin() override {
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = 0.0f;
    std::copy(std::begin(game::kTextPictDB), std::end(game::kTextPictDB), w.TextPictDB);
    std::copy(std::begin(game::kRadarIcons), std::end(game::kRadarIcons), w.RadarIcons);
    for (game::tRadarRiderInfo& rider : w.RadarRiderInfo) rider.Reset();
    w.Race = {};
    std::fill(std::begin(w.Race.Riders), std::end(w.Race.Riders), &w.Race.Other);
    w.Race.Riders[0] = &w.Race.Rider;
    w.Race.Rider.Velocity = game::t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    w.Song = {};
    w.UI.mStateStack.destroyStates();
    w.UI.setFontInterface(&fonts_), w.UI.setInput(&presses_), w.UI.setLocaleInterface(&locale_), w.UI.setSoundInterface(&sound_);
    fonts_.setFont(0, &text_), fonts_.setFont(1, &numbers_);  // cSSXApp's
    w.Results = {};
    w.Chosen = 0;
    w.MenuSounds.clear();
    w.Indoors = false;
    splashes_->reset();
    finish_ = nullptr;
    sinceFinish_ = 0;
    standingsDue_ = standingsUp_ = showing_ = false;
    hud_.reset(new game::cOVStateHUD1P(&w.UI, 0));
    hud_->onCreateScreen();
    clock_ = -1e9;
    song_ = nullptr;
    stepped_ = false;
  }

  void Step(const HudView& v) override {
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = Margin(v);
    game::cHUDRace& race = w.Race;
    const bool waits = v.starts && v.clock < 0.0, through = v.phase == online::RidePhase::Finished;
    // ONLINE: once the finish has been shown, whom the player watches has the display as if they were the one who plays.
    const bool showing = through && v.watching && (!results_ || v.looksOn || standingsDue_ || standingsUp_);
    if (showing && !showing_) sinceWatching_ = 0;
    if (showing != showing_ && results_) hud_->handleEvent(showing ? 4 : 3, nullptr);
    showing_ = showing;
    ++sinceWatching_;
    const bool finished = through && !showing;
    race.State = finished ? game::AIS_EndRace : !waits ? game::AIS_Race : v.clock >= -3.0 ? game::AIS_Countdown : game::AIS_PreRace;
    race.CountdownTicksLeft = race.State == game::AIS_Countdown ? std::clamp(static_cast<int>(std::ceil(-v.clock * 60.0 - 1e-6)), 1, 180) : 0;
    const double time = std::clamp(v.time, 0.0, 360000.0);
    race.EventTimerTick = static_cast<int>(time * 60.0 + 1e-6);
    race.TimeMs = static_cast<int>(time * 1000.0 + 1e-6);
    race.ByPoints = v.event == online::EventKind::Slopestyle, race.NoPoints = v.event == online::EventKind::TimeChallenge;
    race.Knocks[0] = 0;
    const auto mine = std::find_if(v.standings.begin(), v.standings.end(), [](const auto& p) { return p.me; });
    race.Points = mine != v.standings.end() ? static_cast<int>(std::min<u32>(mine->points, 99999999)) : 0;
    if (v.event == online::EventKind::Knockdown && mine != v.standings.end()) {
      const online::Knocks k = online::Knocks::Of(mine->points);
      std::snprintf(race.Knocks, sizeof(race.Knocks), "%d %s  %d %s", k.hits, k.hits == 1 ? "HIT" : "HITS", k.falls, k.falls == 1 ? "FALL" : "FALLS");
    }
    // ONLINE: for whom the player watches as well, while they still ride.
    race.EndOfRaceTimer = v.endsIn > 0.0 && !(showing && v.through) ? static_cast<int>(std::min(v.endsIn, 3600.0) * 60.0 + 0.999) : 0;
    race.TimeLimitTicks = v.limit > 0.0 ? static_cast<int>(std::min(v.limit, 360000.0) * 60.0 + 0.5) : 0;
    if (v.starts && clock_ < 0.0 && clock_ > -1.0 && v.clock >= 0.0) hud_->handleEvent(6, nullptr);  // GO
    clock_ = v.clock;

    w.Options.iUseMetricUnits = v.metric ? 1 : 0;
    game::cHUDRider& rider = race.Rider;
    rider.Finished = finished || (showing && v.through);
    rider.Velocity.x = std::isfinite(v.speed) ? std::min(v.speed, 1000.0f) * 100.0f : 0.0f;
    const float length = std::max(v.length, 0.0f) * 100.0f;
    w.RadarHeader.CourseLength = length;
    w.RadarMarkers.resize(2);
    w.RadarMarkers[1].Distance = length;
    for (const float at : v.checkpoints) w.RadarMarkers.push_back({1, std::clamp(at * 100.0f, 0.0f, length)});
    w.RadarHeader.NumMarkers = static_cast<int>(w.RadarMarkers.size());
    w.RadarRiderInfo[0].Distance = std::clamp(v.distance * 100.0f, 0.0f, length);
    w.RadarRiderInfo[0].NeedsReset = 0;
    const size_t others = std::min(v.others.size(), std::size(w.RadarRiderInfo) - 1);
    race.NumberOfRidersAllocated = static_cast<int>(others) + 1;
    rider.RaceRanking = std::clamp(v.place - 1, 0, static_cast<int>(others));
    for (size_t i = 0; i < others; ++i) {
      w.RadarRiderInfo[i + 1].Distance = std::clamp(v.others[i] * 100.0f, 0.0f, length);
      w.RadarRiderInfo[i + 1].NeedsReset = 0;
    }
    Tricks(v);
    Lens(v);
    // The three best, of a slopestyle event.
    w.NumPlaces = v.event == online::EventKind::Slopestyle && !showing ? static_cast<int>(std::min(v.standings.size(), std::size(w.Places))) : 0;
    for (size_t i = 0; i < static_cast<size_t>(w.NumPlaces); ++i) {
      const online::HudPlaced& p = v.standings[i];
      game::tHUDPlace& place = w.Places[i];
      place.Points = static_cast<int>(std::min<u32>(p.points, 99999999));
      place.Me = p.me;
      const std::string name(v.party ? std::string_view(p.name) : ShortName(p.name));
      std::snprintf(place.Short, sizeof(place.Short), "%s", name.c_str());
      for (char& c : place.Short) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }

    if (v.song && v.song != song_) {
      const auto keep = [](char (&to)[96], const std::string& from) { std::snprintf(to, sizeof(to), "%s", Plain(from).c_str()); };
      keep(w.Song.Name, v.song->title), keep(w.Song.Artist, v.song->artist), keep(w.Song.Album, v.song->album);
      hud_->handleEvent(5, nullptr);
    }
    song_ = v.song;
    hud_->onUpdate();
    if (showing) hud_->mRenderFlags &= ~0x10u;  // ONLINE: nor a slopestyle event's three best, who are on the list (Board)
    if (length <= 0.0f || showing) w.TrackerShown = 0;  // ONLINE: the list says it (Board)
    if (through && results_ && !v.looksOn) AfterFinish(v);
    presses_.Clear();
    stepped_ = true;
  }

  void SetLook(std::span<const std::string> on) override {
    letters_ = ea::ChosenFonts(on);
  }
  void Draw(const HudView& v, std::vector<HudQuad>& out) const override {
    const size_t first = out.size();
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = Margin(v);
    w.Graphics.Quads.clear();
    if (stepped_) splashes_->render();
    if (stepped_) hud_->onRender2D();
    if (stepped_ && showing_) Board(v), Camera(v);
    else if (stepped_ && v.phase != online::RidePhase::Finished) Knocked(v);
    if (results_) w.UI.render2D();
    w.Graphics.State = {};
    if (v.phase == online::RidePhase::Finished && !results_) Best(v);
    Gap(v);
    ToBeat(v);
    Lap(v);
    Lines(v);
    TakeQuads(w, out);
    PickLetters(out, first);
  }

  // In the letters of its numbers, all of them capitals as the game has riders' names there; a name with others is in those of its lines.
  bool Name(std::string_view name, Vec2 at, float height, std::vector<HudQuad>& out) const override {
    if (name.empty() || std::any_of(name.begin(), name.end(), [](char c) { return static_cast<u8>(c) > 0xC3; })) return false;  // neither has more than Latin-1
    std::string plain = Plain(name), capitals = plain;
    for (char& c : capitals) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c);
    const auto has = [](const game::cFont& font, const std::string& text) {
      return std::all_of(text.begin(), text.end(), [&](char c) { return c == ' ' || font.textExtent(1.0f, 1.0f, std::string(1, c).c_str(), nullptr, false) > 0.0f; });
    };
    const bool own = has(numbers_, capitals);
    if (!own && !has(text_, plain)) return false;
    game::cFont& font = own ? numbers_ : text_;
    const char* const text = own ? capitals.c_str() : plain.c_str();
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    const size_t first = out.size();
    const float margin = std::exchange(w.Margin, 0.0f), scale = height / std::max(font.getMaxCharHeight(), 1.0f), shadow = height * 0.07f;
    w.Graphics.Quads.clear();
    w.Graphics.SetDrawLayer(0);
    const game::t2Vector usual(2.0f, 2.0f);
    font.setShadowOffset(game::t2Vector(0.0f, 0.0f));
    font.setScale(scale, scale);
    font.Color = game::tARGB(0.6f, 0.0f, 0.0f, 0.0f);
    font.centertext(at.x + shadow, at.y - height + shadow, text);
    font.Color = game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    font.centertext(at.x, at.y - height, text);
    font.setScale(1.0f, 1.0f);
    font.setShadowOffset(usual);
    TakeQuads(w, out);
    w.Graphics.Quads.clear();
    w.Graphics.State = {};
    w.Margin = margin;
    PickLetters(out, first);
    return true;
  }

private:
  void PickLetters(std::vector<HudQuad>& out, size_t first) const {
    constexpr i32 kFonts = 2;  // the first pictures; the same with enlarged letters and with outlined ones come right after them
    for (size_t i = first; i < out.size(); ++i) {
      i32& picture = out[i].picture;
      if (picture < 0 || picture >= kFonts) continue;
      i32 kind = static_cast<i32>(letters_);
      while (kind > 0 && pictures_[static_cast<size_t>(picture + kFonts * kind)].Empty()) --kind;
      picture += kFonts * kind;
    }
  }

  // cGFFinishlineState::update, then cOVStateManager: the time and the place 3 seconds after the finish, then the standings.
  void AfterFinish(const HudView& v) {
    game::cHUDWorld& w = *world_;
    Results(v);
    if (++sinceFinish_ == kFinishShows) {
      hud_->handleEvent(3, nullptr);  // which makes room for overlays
      finish_ = new game::cOVState_RACE_FINISHOV(&w.UI);
      w.UI.getStateStack()->push(finish_);
    }
    w.UI.update();
    if (finish_ && (finish_->Done || v.watching)) {
      finish_ = nullptr;
      w.UI.getStateStack()->purgeNormalStates();
      standingsDue_ = true;
    }
    // ONLINE: while the player watches somebody still riding, the standings wait for them.
    if (v.watching && standingsUp_) {
      w.UI.getStateStack()->purgeNormalStates();
      standingsUp_ = false, standingsDue_ = true;
    }
    if (standingsDue_ && !v.watching) {
      w.UI.getStateStack()->push(new game::cOVState_FINAL_STANDINGS(&w.UI));
      standingsDue_ = false, standingsUp_ = true;
    }
  }

  // Six at most are shown: the first ones, or those down to this player.
  void Results(const HudView& v) {
    game::tHUDResults& r = world_->Results;
    r = {};
    const auto me = std::find_if(v.standings.begin(), v.standings.end(), [](const online::HudPlaced& p) { return p.me; });
    const size_t mine = me == v.standings.end() ? 0 : static_cast<size_t>(me - v.standings.begin());
    const size_t first = mine >= std::size(r.Rows) ? mine + 1 - std::size(r.Rows) : 0;
    const auto ms = [](double seconds) { return static_cast<int>(std::clamp(seconds, 0.0, 360000.0) * 1000.0 + 1e-6); };
    r.NumRows = static_cast<int>(std::min(v.standings.size() - first, std::size(r.Rows)));
    for (size_t i = 0; i < static_cast<size_t>(r.NumRows); ++i) {
      const online::HudPlaced& p = v.standings[first + i];
      game::tHUDResults::tRow& row = r.Rows[i];
      row.Rank = static_cast<int>(first + i) + 1;
      Write(v.party ? std::string_view(p.name) : ShortName(p.name), row.Name, std::size(row.Name));
      row.TimeMs = p.time ? ms(*p.time) : -1;
      row.Points = static_cast<int>(std::min<u32>(p.points, 99999999));
      if (v.event == online::EventKind::Knockdown) std::snprintf(row.Knocks, sizeof(row.Knocks), "%d\t%d", online::Knocks::Of(p.points).hits, online::Knocks::Of(p.points).falls);
      row.Me = p.me, row.Here = p.here && !p.out;  // for points as well (cRider::updateFinishTest)
    }
    Write(v.course, r.Track, std::size(r.Track));
    Write(v.status, r.Status, std::size(r.Status));
    r.MyPlace = static_cast<int>(mine) + 1;
    r.MyTimeMs = ms(me != v.standings.end() && me->time ? *me->time : v.time);
    r.MyOut = me != v.standings.end() && me->out;
    if (me != v.standings.end()) r.MyPoints = static_cast<int>(std::min<u32>(me->points, 99999999));
    r.PeakEvent = peakEvent_;
    r.ByPoints = v.event == online::EventKind::Slopestyle, r.Knockdown = v.event == online::EventKind::Knockdown;
    r.NewRecord = v.bestNow, r.Party = v.party;
    r.OffersAgain = v.offersAgain, r.CanAgain = v.canAgain;
  }

  int peakEvent_ = -1;  // RideShow's

  static float Margin(const HudView& v) { return std::max(v.width - 640.0f, 0.0f) * 0.5f; }

  i32 Add(const games::common::ShapeImage& shape) {
    pictures_.push_back(shape.image);
    if (shape.storedAlpha) Widen(pictures_.back());
    return static_cast<i32>(pictures_.size() - 1);
  }

  // cUITextureBank::setData: where on which sheet each of the overlays' pictures is. Only the sheets this display uses become
  // pictures, so it looks for its own once first.
  bool ReadElements(std::span<const u8> bytes, const std::vector<games::common::ShapeImage>& sheets) {
    auto& bank = world_->UI.mTextureBank;
    if (!FindElements(bytes, sheets, bank)) return false;
    Begin();
    // Its overlays after the finish, if they can be shown.
    constexpr const char* kScreens[] = {"finishov", "43final_standings", "OV_darkblue"};
    results_ = ReadScreens(bytes, kScreens, world_->UI);
    if (results_) {
      const bool missing = std::exchange(bank.Missing, false);
      game::cOVState_RACE_FINISHOV(&world_->UI).onCreateScreen();
      game::cOVState_FINAL_STANDINGS(&world_->UI).onCreateScreen();
      results_ = !bank.Missing;
      bank.Missing = missing;
    }
    if (!results_) world_->UI.Screens.clear();
    KeepUsed(bank, sheets, pictures_);
    return true;
  }

  // What tricks earn, how they went and what to do about it: the game's list of it, as it is in the rider's show.
  void Tricks(const HudView& v) {
    game::cHUDRider& rider = world_->Race.Rider;
    for (game::cHUDFX& fx : rider.Metrix.HUDfx) fx.expire();
    // Details of this game are RideShow: its style makes no others.
    if (!v.details || std::string_view(v.details->GameId()) != "ssx3") return;
    const RideShow& show = static_cast<const RideShow&>(*v.details);
    rider.IsRidingFakie = show.backwards;
    peakEvent_ = show.peakEvent;
    if (show.gameEvent >= 0 && show.gameEvent < game::kGAMEEVENT_NUM && show.gameMode >= 0 && show.gameMode < game::kGAMEMODE_NUM) {
      game::cBENewRaceInterface::newRace.cGameMode = show.gameMode, game::cBENewRaceInterface::newRace.cGameEvent = show.gameEvent;
    }
    for (const Effect& e : show.effects) {
      if (e.slot < 0 || e.slot >= game::cHUDMetrix::kMostFX || e.id < 0 || e.id >= game::kHFX_Null) continue;
      const float part = e.age / e.lasts;
      game::cHUDFX& fx = rider.Metrix.HUDfx[e.slot];
      fx.ID = static_cast<game::eHUDFXID>(e.id);
      fx.MaxDecay = 1.0f;
      fx.CurDecay = std::isfinite(part) ? std::clamp(part, 0.0f, 1.0f) : 0.0f;
      fx.Data = e.data, fx.AdditionalData = e.more, fx.DisplayInt = e.number;
      std::snprintf(fx.DisplayStr, sizeof(fx.DisplayStr), "%s", e.text.c_str());
    }
  }

  // The drops on the camera (visualfx/splashfx.h), as the game's snowfall (visualfx/snowfall.cpp), landings and camera tell
  // them: of the one the camera belongs to, whoever it follows.
  void Lens(const HudView& v) {
    const auto& own = v.own ? v.own : v.details;
    if (!own || std::string_view(own->GameId()) != "ssx3") return;
    const RideShow& show = static_cast<const RideShow&>(*own);
    if (!show.lens) return;
    const RideShow::Lens& lens = *show.lens;
    game::cHUDWorld& w = *world_;
    if (lens.wiped) splashes_->reset();
    w.Eye = game::t4Vector(lens.eye.x, lens.eye.y, lens.eye.z, 1.0f);
    w.Indoors = lens.indoors;
    constexpr float kFlakes = 500.0f;  // of the game's snow for each of its weather's (content.cpp, cSnowBox)
    splashes_->ReportSnowfall(std::isfinite(v.flakes) ? std::clamp(v.flakes / kFlakes, 0.0f, 100.0f) : 0.0f);
    for (const RideShow::Lens::Splash& s : lens.splashes) {
      if (std::isfinite(s.speed)) splashes_->ReportImpactLocal(s.speed, game::t4Vector(s.at.x, s.at.y, s.at.z, 1.0f));
    }
    splashes_->update();
  }

  // Who is how far while the player watches somebody: on the panel that says which song plays (renderBigRadio), listed as a
  // slopestyle event's best are (kHFX_TotalPoints), below their place.
  void Board(const HudView& v) const {
    if (v.standings.empty()) return;
    game::cHUDWorld& w = *world_;
    constexpr float kLeft = 20.0f, kRow = 18.0f, kHeader = 20.0f, kBorder = 9.0f, kSize = 0.56f, kNameSize = 0.52f, kResult = 78.0f;
    constexpr float kWidth = 236.0f;
    constexpr int kLayer = 27;
    constexpr size_t kMostRows = 8;
    const size_t rows = std::min(v.standings.size(), kMostRows);
    const float height = kHeader + kRow * static_cast<float>(rows) + 2.0f * kBorder;
    const float top = v.event == online::EventKind::Slopestyle ? 24.0f : 92.0f;  // right below their place, which only a race shows
    const float in = std::clamp(static_cast<float>(sinceWatching_) / 30.0f, 0.0f, 1.0f), away = (1.0f - in) * (1.0f - in);
    const float left = kLeft - w.Margin - away * (kLeft + kWidth + 30.0f);

    w.Graphics.SetDrawLayer(kLayer);
    float x = left;
    const float widths[3] = {42.0f, kWidth - 56.0f, 14.0f};
    for (int i = 0; i < 3; ++i) {
      hud_->renderBitmap(hud_->mpGenTexElem[20 + i], game::t2Vector(x, top), game::t2Vector(widths[i], height), game::t2Vector(1.0f, 1.0f), game::tARGB(1.0f, 1.0f, 1.0f, 1.0f));
      x += widths[i];
    }
    const game::t2Vector none(0.0f, 0.0f), usual(2.0f, 2.0f);
    numbers_.setShadowOffset(none), text_.setShadowOffset(none);
    const float from = left + 14.0f, to = left + kWidth - 12.0f;
    const auto write = [](game::cFont& font, std::string line, float at, float y, float size, float room, const game::tARGB& colour) {
      font.Color = colour;
      const float wide = font.textExtent(size, size, line.c_str(), nullptr, false);
      const float fits = wide > room && wide > 0.0f ? size * room / wide : size;  // a long one is smaller, on the same line
      font.setScale(fits, fits);
      font.text(at, y + font.getMaxCharHeight() * (size - fits) * 0.7f, line.c_str());
      return std::min(wide, room);
    };
    w.Graphics.SetDrawLayer(kLayer + 2);
    const bool knocked = v.event == online::EventKind::Knockdown;  // hits and falls, a column for each
    constexpr float kKnocks = 40.0f;
    const auto seen = std::find_if(v.standings.begin(), v.standings.end(), [](const online::HudPlaced& p) { return p.watched; });
    const auto name = [&](const online::HudPlaced& p) { return Plain(v.party ? std::string_view(p.name) : ShortName(p.name)); };
    const auto capitals = [](std::string s) {
      for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      return s;
    };
    if (seen != v.standings.end()) write(numbers_, capitals("Watching " + name(*seen)), from, top + kBorder, kSize, to - from - (knocked ? 2.0f * kKnocks : 0.0f), game::kBigRadioTextHeaderColour);
    if (knocked) {
      for (const auto& [head, at] : {std::pair{"HITS", to - kKnocks}, std::pair{"FALLS", to}}) {
        write(numbers_, head, at - std::min(numbers_.textExtent(0.38f, 0.38f, head, nullptr, false), kKnocks - 6.0f), top + kBorder + 3.0f, 0.38f, kKnocks - 6.0f, game::kBigRadioTextSongColour);
      }
    }
    // Down to the one who is watched, if there are more than fit.
    const size_t shown = seen == v.standings.end() ? 0 : static_cast<size_t>(seen - v.standings.begin()), first = shown >= rows ? shown + 1 - rows : 0;
    for (size_t i = 0; i < rows; ++i) {
      const online::HudPlaced& p = v.standings[first + i];
      const float y = top + kBorder + kHeader + kRow * static_cast<float>(i);
      const size_t rank = first + i + 1;
      if (p.watched) {
        w.Graphics.SetDrawLayer(kLayer + 1);
        hud_->renderQuad(game::t2Vector(from - 4.0f, y - 1.0f), game::t2Vector(to - from + 8.0f, kRow - 1.0f), game::t2Vector(1.0f, 1.0f), game::cfm_sav::FE_HUD_SlopeStyle_kSSPlayerRankBoxColour);
        w.Graphics.SetDrawLayer(kLayer + 2);
      }
      if (p.here && !p.out) {  // how far down they are
        const game::t2Vector at(from + 27.0f, y + kRow - 4.0f), all(to - from - 27.0f, 1.8f);
        w.Graphics.SetDrawLayer(kLayer + 1);
        hud_->renderQuad(at, all, game::t2Vector(1.0f, 1.0f), game::tARGB(0.35f, 0.0f, 0.0f, 0.0f));
        w.Graphics.SetDrawLayer(kLayer + 2);
        if (const float done = v.Done(p); done > 0.0f) hud_->renderQuad(at, game::t2Vector(all.x * done, all.y), game::t2Vector(1.0f, 1.0f), game::tARGB(1.0f, 1.0f, 1.0f, 1.0f));
      }
      const game::tARGB colour = p.me ? game::tARGB(1.0f, 1.0f, 1.0f, 0.0f) : game::kBigRadioTextSongColour;
      const float digit = write(numbers_, std::to_string(rank), from, y, kSize, 30.0f, colour);
      write(numbers_, rank % 10 == 1 && rank != 11 ? "ST" : rank % 10 == 2 && rank != 12 ? "ND" : rank % 10 == 3 && rank != 13 ? "RD" : "TH", from + digit + 1.0f, y + 1.0f, kSize * 0.5f, 30.0f, colour);
      char result[32];
      if (!p.here) std::snprintf(result, sizeof(result), "LEFT");
      else if (p.out) std::snprintf(result, sizeof(result), "DNF");
      else if (knocked) std::snprintf(result, sizeof(result), "%d", online::Knocks::Of(p.points).falls);
      else if (v.event == online::EventKind::Slopestyle) std::snprintf(result, sizeof(result), "%u", std::min<u32>(p.points, 99999999));
      else if (p.time) game::port_time_text(static_cast<int>(std::clamp(*p.time, 0.0, 360000.0) * 1000.0 + 1e-6), result, sizeof(result));
      else std::snprintf(result, sizeof(result), "%d M", static_cast<int>(std::clamp(std::isfinite(p.left) ? p.left : 0.0f, 0.0f, 1e6f) + 0.5f));
      const float wide = std::min(numbers_.textExtent(kSize, kSize, result, nullptr, false), kResult);
      write(numbers_, result, to - wide, y, kSize, kResult, colour);
      if (knocked && p.here && !p.out) {
        const std::string hits = std::to_string(online::Knocks::Of(p.points).hits);
        write(numbers_, hits, to - kKnocks - numbers_.textExtent(kSize, kSize, hits.c_str(), nullptr, false), y, kSize, kKnocks, colour);
      }
      write(text_, name(p), from + 27.0f, y, kNameSize, to - (knocked ? 2.0f * kKnocks : wide) - 6.0f - from - 27.0f, colour);
    }
    numbers_.setScale(1.0f, 1.0f), text_.setScale(1.0f, 1.0f);
    numbers_.setShadowOffset(usual), text_.setShadowOffset(usual);
  }

  // The hits and falls of a knockdown, which the game never had, on the same panel beside the place: this player, who is before them
  // and who is after.
  void Knocked(const HudView& v) const {
    if (v.event != online::EventKind::Knockdown || v.standings.empty()) return;
    game::cHUDWorld& w = *world_;
    constexpr float kRow = 17.0f, kBorder = 8.0f, kSize = 0.5f, kHeadSize = 0.38f, kTop = 18.0f, kClock = 262.0f;
    constexpr int kLayer = 27;
    constexpr size_t kMostRows = 3;
    const float left = (v.place > 9 ? 124.0f : 102.0f) - w.Margin, width = std::min(232.0f, kClock - left);  // up to the clock
    const float kNumber = width < 200.0f ? 26.0f : 34.0f;
    const size_t rows = std::min(v.standings.size(), kMostRows);
    const size_t mine = static_cast<size_t>(std::find_if(v.standings.begin(), v.standings.end(), [](const auto& p) { return p.me; }) - v.standings.begin());
    const size_t first = std::min(mine > 0 ? mine - 1 : 0, v.standings.size() - rows);
    w.Graphics.SetDrawLayer(kLayer);
    float x = left;
    const float widths[3] = {42.0f, width - 56.0f, 14.0f};
    for (int i = 0; i < 3; ++i) {
      hud_->renderBitmap(hud_->mpGenTexElem[20 + i], game::t2Vector(x, kTop), game::t2Vector(widths[i], kRow * static_cast<float>(rows + 1) + 2.0f * kBorder), game::t2Vector(1.0f, 1.0f),
                         game::tARGB(1.0f, 1.0f, 1.0f, 1.0f));
      x += widths[i];
    }
    w.Graphics.SetDrawLayer(kLayer + 2);
    const game::t2Vector none(0.0f, 0.0f), usual(2.0f, 2.0f);
    numbers_.setShadowOffset(none), text_.setShadowOffset(none);
    const float from = left + 12.0f, to = left + width - 10.0f;
    const auto write = [](game::cFont& font, const std::string& line, float at, float y, float size, float room, bool ends, const game::tARGB& colour) {
      font.Color = colour;
      const float wide = font.textExtent(size, size, line.c_str(), nullptr, false);
      const float fits = wide > room && wide > 0.0f ? size * room / wide : size;
      font.setScale(fits, fits);
      font.text(ends ? at - std::min(wide, room) : at, y + font.getMaxCharHeight() * (size - fits) * 0.7f, line.c_str());
    };
    write(numbers_, "HITS", to - kNumber - 6.0f, kTop + kBorder + 3.0f, kHeadSize, kNumber, true, game::kBigRadioTextSongColour);
    write(numbers_, "FALLS", to, kTop + kBorder + 3.0f, kHeadSize, kNumber, true, game::kBigRadioTextSongColour);
    for (size_t i = 0; i < rows; ++i) {
      const online::HudPlaced& p = v.standings[first + i];
      const online::Knocks knocks = online::Knocks::Of(p.points);
      const float y = kTop + kBorder + kRow * static_cast<float>(i + 1);
      const game::tARGB colour = p.me ? game::tARGB(1.0f, 1.0f, 1.0f, 0.0f) : game::kBigRadioTextSongColour;
      write(numbers_, std::to_string(first + i + 1), from, y, kSize, 20.0f, false, colour);
      write(text_, Plain(v.party ? std::string_view(p.name) : ShortName(p.name)), from + 22.0f, y, kSize, to - from - 22.0f - 2.0f * kNumber - 12.0f, false, colour);
      write(numbers_, p.here ? std::to_string(knocks.hits) : "LEFT", to - kNumber - 6.0f, y, kSize, kNumber, true, colour);
      if (p.here) write(numbers_, std::to_string(knocks.falls), to, y, kSize, kNumber, true, colour);
    }
    numbers_.setScale(1.0f, 1.0f), text_.setScale(1.0f, 1.0f);
    numbers_.setShadowOffset(usual), text_.setShadowOffset(usual);
  }

  // Which camera the player watches them with, in the bottom right corner.
  void Camera(const HudView& v) const {
    if (v.camera.empty()) return;
    constexpr float kSize = 0.6f, kRight = 24.0f;
    const float bottom = v.lines.empty() ? 456.0f : 428.0f;  // above what is said at the bottom, which can be long
    std::string line = Plain(v.camera);
    for (char& c : line) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    world_->Graphics.SetDrawLayer(29);
    numbers_.setScale(kSize, kSize);
    numbers_.Color = game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    numbers_.text(640.0f + world_->Margin - kRight - numbers_.textExtent(kSize, kSize, line.c_str(), nullptr, false), bottom - numbers_.getMaxCharHeight() * kSize, line.c_str());
    numbers_.setScale(1.0f, 1.0f);
  }

  // The best time so far, below theirs (renderFinishMessage).
  void Best(const HudView& v) const {
    if (v.best <= 0.0 || !stepped_ || v.event == online::EventKind::Slopestyle) return;  // where a time is no result
    const auto& def = layout_->HUD1P[game::kHUD_Finish];
    game::t2Vector at, size, scale;
    def.getPos(at);
    def.getSize(size, nullptr);
    def.getScale(scale);
    at.y = hud_->calcElemPosY(at.y, size.y, scale.y, def.pivotY) + size.y * scale.y + numbers_.getMaxCharHeight() * scale.y * game::cfm_sav::FE_HUD_Finish_kFinishResultsMsgScaleMult + 6.0f;
    char time[32];
    game::port_time_text(static_cast<int>(std::min(v.best, 360000.0) * 1000.0 + 1e-6), time, sizeof(time));
    world_->Graphics.SetDrawLayer(def.layer);
    numbers_.setScale(1.0f, 1.0f);
    numbers_.Color = v.bestNow ? game::kBoostBarLowColour : game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    numbers_.centertext(at.x, at.y, v.bestNow ? "BEST TIME" : (std::string("BEST ") + time).c_str());
  }

  // To the ghost, which the game has none of: right of its clock, and at the finish under that time until the game's own
  // screens come up there.
  void Gap(const HudView& v) const {
    const bool finished = v.phase == online::RidePhase::Finished;
    if (v.gap.empty() || v.watching || (finished && (showing_ || (results_ && sinceFinish_ >= kFinishShows)))) return;
    if (!finished && !hud_->mClockShown) return;
    const float kSize = finished ? 1.0f : 0.75f;
    const std::string gap = Plain(v.gap);
    world_->Graphics.SetDrawLayer(27);
    numbers_.setScale(kSize, kSize);
    numbers_.Color = v.ahead ? game::tARGB(1.0f, 0.35f, 1.0f, 0.45f) : game::tARGB(1.0f, 1.0f, 0.4f, 0.35f);
    if (finished) numbers_.centertext(320.0f, 268.0f, gap.c_str());
    else numbers_.text(hud_->mTimeEnd.x + 12.0f, hud_->mTimeEnd.y, gap.c_str());
    numbers_.setScale(1.0f, 1.0f);
  }

  // What is left of the time to beat, under the clock's height in the middle, green and then red: SSX Tricky's way (cHUDOverlay), as
  // this game has none.
  void ToBeat(const HudView& v) const {
    if (v.toBeat <= 0.0 || v.watching || v.phase != online::RidePhase::Riding || !hud_->mClockShown) return;
    const double left = v.LeftToBeat();
    const int hundredths = static_cast<int>(std::min(std::abs(left), 5999.0) * 100.0);
    const std::string time = std::format("{}{}:{:02}.{:02}", left < 0.0 ? "-" : "", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    constexpr float kSize = 1.0f;
    world_->Graphics.SetDrawLayer(27);
    numbers_.setScale(kSize, kSize);
    numbers_.Color = left > 0.0 ? game::tARGB(1.0f, 0.35f, 1.0f, 0.45f) : game::tARGB(1.0f, 1.0f, 0.4f, 0.35f);
    // From where it always begins, so that it stands still.
    numbers_.text(320.0f - numbers_.textExtent(kSize, kSize, "0:00.00", nullptr, false) * 0.5f, 96.0f, time.c_str());
  }

  // Its own courses all go straight down, so the game has nothing for this either: right of its clock, under the gap to a ghost.
  void Lap(const HudView& v) const {
    if (v.laps < 2 || v.event == online::EventKind::Freeride || !hud_->mClockShown || (v.phase == online::RidePhase::Finished && !v.watching)) return;
    constexpr float kSize = 0.75f;
    world_->Graphics.SetDrawLayer(27);
    numbers_.setScale(kSize, kSize);
    numbers_.Color = v.lap == v.laps ? game::kBoostBarLowColour : game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    numbers_.text(hud_->mTimeEnd.x + 12.0f, hud_->mTimeEnd.y + numbers_.getMaxCharHeight() * kSize, (v.lap == v.laps ? std::string("FINAL LAP") : std::format("LAP {}/{}", v.lap, v.laps)).c_str());
    numbers_.setScale(1.0f, 1.0f);
  }

  void Lines(const HudView& v) const {
    if (v.watching && results_ && !showing_ && v.phase == online::RidePhase::Finished) return;  // the finish is still shown there
    const float room = v.width - 260.0f;  // between the speed and the meter
    float scale = 0.7f;                   // of the game's help lines, less if one wouldn't fit
    std::vector<std::string> lines;
    for (const std::string& line : v.lines) {
      lines.push_back(Plain(line));
      scale = std::min(scale, room / std::max(text_.textExtent(1.0f, 1.0f, lines.back().c_str(), nullptr, false), 1.0f));
    }
    const float step = text_.getMaxCharHeight() * scale + 1.0f;
    float y = 460.0f - step * static_cast<float>(lines.size());
    world_->Graphics.SetDrawLayer(27);
    text_.setScale(scale, scale);
    text_.Color = game::tARGB(1.0f, 1.0f, 1.0f, 0.0f);
    for (const std::string& line : lines) {
      text_.centertext(320.0f, y, line.c_str());
      y += step;
    }
    text_.setScale(1.0f, 1.0f);
  }

  std::vector<Image> pictures_;
  ea::Fonts letters_ = ea::Fonts::Vectorized;
  mutable game::cFont numbers_, text_;  // writing sets their size and colour
  std::unique_ptr<game::tHUDLayout> layout_ = std::make_unique<game::tHUDLayout>();
  // The overlays' ways out, which the world below refers to.
  game::cUIFontInterface fonts_;
  Locale locale_;
  Presses presses_;
  game::cOVSound sound_;
  bool results_ = false;
  game::cOVState_RACE_FINISHOV* finish_ = nullptr;  // while it shows
  bool standingsDue_ = false, standingsUp_ = false;
  static constexpr int kFinishShows = 180;          // steps that the time stands there before the game's screens
  static constexpr int kFinishScreen = 170;         // and those have the first of them, which goes away after 180
  int sinceFinish_ = 0;                             // steps
  bool showing_ = false;                            // the display of whom the player watches,
  int sinceWatching_ = 0;                           // for so many steps
  std::unique_ptr<game::cHUDWorld> world_ = std::make_unique<game::cHUDWorld>();
  std::unique_ptr<game::cOVStateHUD1P> hud_;
  std::unique_ptr<game::cSplashManager> splashes_ = std::make_unique<game::cSplashManager>(0);
  std::shared_ptr<const online::SongPlaying> song_;
  double clock_ = 0.0;
  bool stepped_ = false;
};

}  // namespace

std::unique_ptr<online::Hud> MakeHud(const HudFiles& files, std::string* error) {
  auto hud = std::make_unique<RaceHud>();
  if (!hud->Load(files, error)) return nullptr;
  return hud;
}

}  // namespace ssx::online::ssx3
