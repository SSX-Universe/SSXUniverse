// SSX 3's race display. What is shown, where, when and how it moves is the game's own code (cOVStateHUD1P, in
// game/fe/ovstatehud.cpp). Here are the files it is made of, read and checked first as the game trusts them, how a race is
// told to it. After the finish come the game's overlays, in the same way: the time and the place, then the standings with
// what can be done next (game/fe/ovstateeventresults.cpp, shown by the game's ui/). Without those, a few words of ours say it.
#include "hud.h"

#include "bytes.h"
#include "program.h"
#include "screens.h"
#include "show.h"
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

// The console's alpha, 128 for solid, as everyone else has it.
void Widen(Image& image) {
  for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(image.rgba[i] * 255 / 128, 255));
}

// A font's letters for the game's cFont, and the picture they are on.
bool ReadFont(std::span<const u8> file, game::cFont& font, std::vector<Image>& pictures) {
  const Bytes d(file);
  const size_t table = d.U32(0x14), shape = d.U32(0x1C);
  const u32 count = d.U16(0xA);
  const u32 width = d.U16(shape + 4), height = d.U16(shape + 6);
  if (count == 0 || count > 4096 || width == 0 || height == 0 || width > 1024 || height > 1024 || !d.Has(table, size_t{count} * sizeof(game::tGlyph))) return false;
  const size_t bytes = (size_t{width} * height + 1) / 2;
  if (!d.Has(shape + 16, bytes)) return false;
  std::array<u8, 64> palette;
  for (size_t i = 0; i < 16; ++i) {  // cFont::downloadTexture: white, from clear to solid
    palette[i * 4] = palette[i * 4 + 1] = palette[i * 4 + 2] = 255;
    palette[i * 4 + 3] = static_cast<u8>((i << 7) / 15);
  }
  Image sheet;
  if (!games::common::DecodeRawShape({.format = 1, .width = width, .height = height, .pixels = file.subspan(shape + 16, bytes), .palette = palette}, sheet)) return false;
  Widen(sheet);
  font.linkFont(reinterpret_cast<const char*>(file.data()), static_cast<int>(pictures.size()), static_cast<int>(width), static_cast<int>(height));
  pictures.push_back(std::move(sheet));
  return true;
}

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

// Into the one byte a letter that the fonts have.
std::string Plain(std::string_view text) {
  std::string out;
  while (!text.empty()) {
    const u8 first = static_cast<u8>(text[0]);
    const size_t more = std::min<size_t>(first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0, text.size() - 1);
    u32 code = more == 2 ? first & 0x0F : more == 1 ? first & 0x1F : first;
    for (size_t i = 1; i <= more; ++i) code = code << 6 | (static_cast<u8>(text[i]) & 0x3F);
    text.remove_prefix(more + 1);
    if (code == 0xB7) code = '-';  // neither font has a middle dot
    if (code > 0 && code < 256) out += static_cast<char>(code);
  }
  return out;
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

// The game's words, as its UI looks them up.
class Locale final : public game::cUILocaleInterface {
public:
  void Read(const Words& words) { words_ = &words; }
  void Done() { words_ = nullptr; }  // whatever is asked for from now on has been before
  unsigned short* getStringByHash(unsigned int hash) override {
    auto found = known_.find(hash);
    if (found == known_.end()) {
      if (!words_) return nullptr;
      const std::u16string text = words_->Letters(hash);
      std::vector<unsigned short> letters(text.begin(), text.end());
      letters.push_back(0);
      found = known_.emplace(hash, std::move(letters)).first;
    }
    return found->second.size() > 1 ? found->second.data() : nullptr;
  }

private:
  const Words* words_ = nullptr;
  std::map<unsigned int, std::vector<unsigned short>> known_;
};

// What was pressed since the last step, as the first of the two pads that the game asks.
class Presses final : public game::cUIInput {
public:
  void Press(online::HudKey key) { down_[static_cast<size_t>(key)] = true; }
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
      for (const char* name : {"kT_cmnRaceCaps", "kT_OVRCMNMultiPlayResults", "kT_OVRCMNQuickPlayResults", "kT_OVRCMNTime", "kT_OVRCMNScore", "kT_OVRCMNTimeLeft", "kT_OVRCMNWaitPlayer", "kT_cmnSlopeCaps", "kT_cmnBigAirCaps", "kT_cmnPipeCaps", "kT_OVRCMNCongratP1", "kT_OVRCongratulationsGold",
                               "kT_OVRCongratulationsSilver", "kT_OVRCongratulationsBronze", "kT_OVRHELPSorryLose", "kT_BTNRestart", "kT_BTNQuit"}) {
        locale_.getStringByHash(game::GetHashValue32(name));
      }
      for (const game::tUIScreenData& screen : w.UI.Screens) Remember(screen.mData);
      locale_.Done();
    }
    return true;
  }

  bool ShowsResults() const override { return results_; }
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
    const bool showing = through && v.watching && (!results_ || standingsDue_ || standingsUp_);
    if (showing && !showing_) sinceWatching_ = 0;
    if (showing != showing_ && results_) hud_->handleEvent(showing ? 4 : 3, nullptr);
    showing_ = showing;
    ++sinceWatching_;
    const bool finished = through && !showing;
    race.State = finished ? game::AIS_EndRace : !waits ? game::AIS_Race : v.clock >= -3.0 ? game::AIS_Countdown : game::AIS_PreRace;
    race.CountdownTicksLeft = race.State == game::AIS_Countdown ? std::clamp(static_cast<int>(std::ceil(-v.clock * 60.0 - 1e-6)), 1, 180) : 0;
    const double time = std::clamp(v.time, 0.0, 360000.0);
    race.EventTimerTick = static_cast<int>(time * 60.0 + 1e-6);
    race.TimeMs = static_cast<int>(time * 1000.0 + 0.5);
    race.EndOfRaceTimer = v.endsIn > 0.0 ? static_cast<int>(std::min(v.endsIn, 3600.0) * 60.0 + 0.999) : 0;
    race.TimeLimitTicks = v.limit > 0.0 ? static_cast<int>(std::min(v.limit, 360000.0) * 60.0 + 0.5) : 0;
    if (v.starts && clock_ < 0.0 && clock_ > -1.0 && v.clock >= 0.0) hud_->handleEvent(6, nullptr);  // GO
    clock_ = v.clock;

    w.Options.iUseMetricUnits = v.metric ? 1 : 0;
    game::cHUDRider& rider = race.Rider;
    rider.Finished = finished || (showing && v.through);
    rider.Velocity.x = std::isfinite(v.speed) ? std::min(v.speed, 1000.0f) * 100.0f : 0.0f;
    const float length = std::max(v.length, 0.0f) * 100.0f;
    w.RadarHeader.CourseLength = length;
    w.RadarHeader.NumMarkers = 2;
    w.RadarMarkers[1].Distance = length;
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
    if (through && results_) AfterFinish(v);
    presses_.Clear();
    stepped_ = true;
  }

  void Draw(const HudView& v, std::vector<HudQuad>& out) const override {
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = Margin(v);
    w.Graphics.Quads.clear();
    if (stepped_) splashes_->render();
    if (stepped_) hud_->onRender2D();
    if (stepped_ && showing_) Board(v), Camera(v);
    if (results_) w.UI.render2D();
    w.Graphics.State = {};
    if (v.phase == online::RidePhase::Finished && !results_) Best(v);
    Lines(v);
    const size_t first = out.size();
    const auto colour = [](const game::tARGB& c) { return Color(c.R, c.G, c.B, c.A); };
    for (const game::tHUDQuad& q : w.Graphics.Quads) {
      if (q.Shape != game::tHUDQuad::kRect) {
        HudQuad& shape = out.emplace_back();
        shape.shape = q.Shape == game::tHUDQuad::kLine ? HudQuad::Shape::Line : HudQuad::Shape::Triangle;
        shape.layer = q.Layer;
        for (size_t i = 0; i < 3; ++i) shape.points[i] = Vec2(q.Points[i].x + w.Margin, q.Points[i].y), shape.colours[i] = colour(q.Colours[i]);
        continue;
      }
      out.push_back({q.Texture, Vec2(q.X + w.Margin, q.Y), Vec2(q.W, q.H), Vec2(q.U0, q.V0), Vec2(q.U1, q.V1), Color(q.Colour.R, q.Colour.G, q.Colour.B, q.Colour.A), q.Layer});
      out.back().angle = q.Angle;
    }
    std::stable_sort(out.begin() + static_cast<std::ptrdiff_t>(first), out.end(), [](const HudQuad& a, const HudQuad& b) { return a.layer < b.layer; });
  }

private:
  // The texts on a screen have their words by number (tUIText::mStringID).
  void Remember(const std::vector<char>& screen) {
    const Bytes d({reinterpret_cast<const u8*>(screen.data()), screen.size()});
    size_t at = d.U32(4);
    const u32 count = d.U32(at);
    at += 4;
    for (u32 i = 0; i < count; ++i, at += d.U16(at + 2)) {
      if (d.U16(at) == 0x17) locale_.getStringByHash(d.U32(at + 0x24));
    }
    locale_.getStringByHash(0x0EEA5FD5);  // a record
  }

  // cGFFinishlineState::update, then cOVStateManager: the time and the place 3 seconds after the finish, then the standings.
  void AfterFinish(const HudView& v) {
    game::cHUDWorld& w = *world_;
    Results(v);
    if (++sinceFinish_ == 180) {
      hud_->handleEvent(3, nullptr);  // which makes room for overlays
      finish_ = new game::cOVState_RACE_FINISHOV(&w.UI);
      w.UI.getStateStack()->push(finish_);
    }
    w.UI.update();
    if (finish_ && finish_->Done) {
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
    const auto ms = [](double seconds) { return static_cast<int>(std::clamp(seconds, 0.0, 360000.0) * 1000.0 + 0.5); };
    r.NumRows = static_cast<int>(std::min(v.standings.size() - first, std::size(r.Rows)));
    for (size_t i = 0; i < static_cast<size_t>(r.NumRows); ++i) {
      const online::HudPlaced& p = v.standings[first + i];
      game::tHUDResults::tRow& row = r.Rows[i];
      row.Rank = static_cast<int>(first + i) + 1;
      Write(v.party ? std::string_view(p.name) : ShortName(p.name), row.Name, std::size(row.Name));
      row.TimeMs = p.time ? ms(*p.time) : -1;
      row.Points = static_cast<int>(std::min<u32>(p.points, 99999999));
      row.Me = p.me, row.Here = p.here && !p.out;
    }
    Write(v.course, r.Track, std::size(r.Track));
    Write(v.status, r.Status, std::size(r.Status));
    r.MyPlace = static_cast<int>(mine) + 1;
    r.MyTimeMs = ms(me != v.standings.end() && me->time ? *me->time : v.time);
    r.MyOut = me != v.standings.end() && me->out;
    if (me != v.standings.end()) r.MyPoints = static_cast<int>(std::min<u32>(me->points, 99999999));
    r.ByPoints = v.event == online::EventKind::Slopestyle;
    r.NewRecord = v.bestNow, r.Party = v.party;
    r.OffersAgain = v.offersAgain, r.CanAgain = v.canAgain;
  }

  static float Margin(const HudView& v) { return std::max(v.width - 640.0f, 0.0f) * 0.5f; }

  template <class Read>
  static bool Unpacked(std::span<const u8> file, Read read) {
    if (!games::common::IsRefPack(file)) return read(file);
    std::vector<u8> bytes;
    return games::common::RefPackDecompress(file, bytes) && read(bytes);
  }

  i32 Add(const games::common::ShapeImage& shape) {
    pictures_.push_back(shape.image);
    if (shape.storedAlpha) Widen(pictures_.back());
    return static_cast<i32>(pictures_.size() - 1);
  }

  // cUITextureBank::setData: where on which sheet each of the overlays' pictures is. Only the sheets this display uses become
  // pictures, so it looks for its own once first.
  bool ReadElements(std::span<const u8> bytes, const std::vector<games::common::ShapeImage>& sheets) {
    const Bytes d(bytes);
    const size_t table = d.U32(0x10);
    const u32 count = d.U32(table);
    if (!d.Has(table + 4, size_t{count} * 24)) return false;
    auto& bank = world_->UI.mTextureBank;
    for (u32 i = 0; i < count; ++i) {
      const size_t at = table + 4 + size_t{i} * 24;
      const u32 sheet = d.U8(at + 5);
      game::cTextureElement e;
      e.mHashID = d.U32(at);
      e.mLeft = d.F32(at + 8), e.mTop = d.F32(at + 12), e.mRight = d.F32(at + 16), e.mBottom = d.F32(at + 20);
      const auto inside = [](float v) { return v >= 0.0f && v <= 1.0f; };
      if (sheet >= sheets.size() || sheets[sheet].image.Empty() || !inside(e.mLeft) || !inside(e.mTop) || !inside(e.mRight) || !inside(e.mBottom)) continue;
      e.mSourceShape = static_cast<int>(sheet);
      bank.Elements.push_back(e);
    }
    bank.Nothing.mSourceShape = game::cGraphicsMan::kNothing;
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
    std::map<int, i32> pictures;
    for (game::cTextureElement& e : bank.Elements) {
      if (!e.Used) continue;
      const auto [it, added] = pictures.try_emplace(e.mSourceShape, 0);
      if (added) it->second = Add(sheets[static_cast<size_t>(e.mSourceShape)]);
      e.mSourceShape = it->second;
    }
    std::erase_if(bank.Elements, [](const game::cTextureElement& e) { return !e.Used; });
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
    const auto seen = std::find_if(v.standings.begin(), v.standings.end(), [](const online::HudPlaced& p) { return p.watched; });
    const auto name = [&](const online::HudPlaced& p) { return Plain(v.party ? std::string_view(p.name) : ShortName(p.name)); };
    const auto capitals = [](std::string s) {
      for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      return s;
    };
    if (seen != v.standings.end()) write(numbers_, capitals("Watching " + name(*seen)), from, top + kBorder, kSize, to - from, game::kBigRadioTextHeaderColour);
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
      const game::tARGB colour = p.me ? game::tARGB(1.0f, 1.0f, 1.0f, 0.0f) : game::kBigRadioTextSongColour;
      const float digit = write(numbers_, std::to_string(rank), from, y, kSize, 30.0f, colour);
      write(numbers_, rank % 10 == 1 && rank != 11 ? "ST" : rank % 10 == 2 && rank != 12 ? "ND" : rank % 10 == 3 && rank != 13 ? "RD" : "TH", from + digit + 1.0f, y + 1.0f, kSize * 0.5f, 30.0f, colour);
      char result[32];
      if (!p.here) std::snprintf(result, sizeof(result), "LEFT");
      else if (p.out) std::snprintf(result, sizeof(result), "DNF");
      else if (v.event == online::EventKind::Slopestyle) std::snprintf(result, sizeof(result), "%u", std::min<u32>(p.points, 99999999));
      else if (p.time) game::port_time_text(static_cast<int>(std::clamp(*p.time, 0.0, 360000.0) * 1000.0 + 0.5), result, sizeof(result));
      else std::snprintf(result, sizeof(result), "%d M", static_cast<int>(std::clamp(std::isfinite(p.left) ? p.left : 0.0f, 0.0f, 1e6f) + 0.5f));
      const float wide = std::min(numbers_.textExtent(kSize, kSize, result, nullptr, false), kResult);
      write(numbers_, result, to - wide, y, kSize, kResult, colour);
      write(text_, name(p), from + 27.0f, y, kNameSize, to - wide - 6.0f - from - 27.0f, colour);
    }
    numbers_.setScale(1.0f, 1.0f), text_.setScale(1.0f, 1.0f);
    numbers_.setShadowOffset(usual), text_.setShadowOffset(usual);
  }

  // Which camera the player watches them with, in the bottom right corner.
  void Camera(const HudView& v) const {
    if (v.camera.empty()) return;
    constexpr float kSize = 0.6f, kRight = 24.0f, kBottom = 456.0f;
    std::string line = Plain(v.camera);
    for (char& c : line) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    world_->Graphics.SetDrawLayer(29);
    numbers_.setScale(kSize, kSize);
    numbers_.Color = game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    numbers_.text(640.0f + world_->Margin - kRight - numbers_.textExtent(kSize, kSize, line.c_str(), nullptr, false), kBottom - numbers_.getMaxCharHeight() * kSize, line.c_str());
    numbers_.setScale(1.0f, 1.0f);
  }

  // The best time so far, below theirs (renderFinishMessage).
  void Best(const HudView& v) const {
    if (v.best <= 0.0 || !stepped_) return;
    const auto& def = layout_->HUD1P[game::kHUD_Finish];
    game::t2Vector at, size, scale;
    def.getPos(at);
    def.getSize(size, nullptr);
    def.getScale(scale);
    at.y = hud_->calcElemPosY(at.y, size.y, scale.y, def.pivotY) + size.y * scale.y + numbers_.getMaxCharHeight() * scale.y * game::cfm_sav::FE_HUD_Finish_kFinishResultsMsgScaleMult + 6.0f;
    char time[32];
    game::port_time_text(static_cast<int>(std::min(v.best, 360000.0) * 1000.0 + 0.5), time, sizeof(time));
    world_->Graphics.SetDrawLayer(def.layer);
    numbers_.setScale(1.0f, 1.0f);
    numbers_.Color = v.bestNow ? game::kBoostBarLowColour : game::tARGB(1.0f, 1.0f, 1.0f, 1.0f);
    numbers_.centertext(at.x, at.y, v.bestNow ? "BEST TIME" : (std::string("BEST ") + time).c_str());
  }

  void Lines(const HudView& v) const {
    if (v.watching && results_ && !showing_) return;  // the finish is still shown there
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
