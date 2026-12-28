#include "course_map.h"

#include "../ea/fonts.h"

#include "program.h"
#include "screens.h"
#include "ui_files.h"
#include "words.h"

#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "bx/hashname.h"
#include "fe/fesound.h"
#include "fe/ovstatemap.h"
#include "fe/ovstatemapclass.h"
#include "render/font.h"
#include "ui/uiinput.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <tuple>
#include <utility>

namespace ssx::online::ssx3 {
namespace {

// In the game's memory: kPeakFreerideLocations and cBELibrary::pictureDB.
constexpr u32 kLocationsAt = 0x00478D38, kPicturesAt = 0x00440770;
constexpr const char *kTransport = "map-transport", *kSessions = "map-sessions";

bool Ends(std::span<const char> text) { return std::find(text.begin(), text.end(), '\0') != text.end(); }

bool ReadTables(std::span<const u8> program, game::tHUDMap& out) {
  const Bytes d(program);
  const auto read = [&](u32 address, auto& table) {
    const size_t at = InProgram(d, address, sizeof(table));
    if (at != 0) std::memcpy(&table, program.data() + at, sizeof(table));
    return at != 0;
  };
  if (!read(kLocationsAt, out.FreerideLocations) || !read(kPicturesAt, out.Pictures)) return false;
  for (const auto& peak : out.FreerideLocations) {
    for (const game::tMapLocation& l : peak) {
      if (l.location < 0 || l.location > game::kMAX_LOCATIONS || !Ends(l.labelName) || !Ends(l.eventDescriptionStr) || !Ends(l.pathName)) return false;
    }
  }
  return std::all_of(std::begin(out.Pictures), std::end(out.Pictures), [](const game::tBEPictureDB& p) {
    const float wide = p.world_bottomright_x - p.world_topleft_x, high = p.world_bottomright_y - p.world_topleft_y;
    return p.iLocationID >= 0 && p.iLocationID < game::kMAX_LOCATIONS && Ends(p.strFileName) && std::isfinite(wide) && std::isfinite(high) && std::abs(wide) > 1.0f && std::abs(high) > 1.0f;
  });
}

class Presses final : public game::cUIInput {
public:
  void Press(online::HudKey key) { down_[static_cast<size_t>(key)] = true; }
  void Clear() { down_ = {}; }
  bool getState(char key) const override { return key >= 0 && key < 4 && down_[static_cast<size_t>(key)]; }
  bool isUp() const override { return Is(online::HudKey::Up); }
  bool isDown() const override { return Is(online::HudKey::Down); }
  bool isNext() const override { return Is(online::HudKey::Accept); }
  bool isPrevious() const override { return Is(online::HudKey::Back); }
  bool keyPressed() const override { return std::find(down_.begin(), down_.end(), true) != down_.end(); }
  bool isActive() override { return getPadNum() == 0; }

private:
  bool Is(online::HudKey key) const { return down_[static_cast<size_t>(key)]; }
  std::array<bool, 6> down_{};
};

class MountainMap final : public online::CourseMap {
public:
  explicit MountainMap(const SceneThings& mountain) : mountain_(mountain) {}
  ~MountainMap() override { Close(); }

  bool Load(const std::string& filesDir, std::string* error) {
    const auto fail = [&](std::string why) {
      if (error) *error = std::move(why);
      return false;
    };
    const auto read = [&](const std::string& path, std::vector<u8>& to) { return platform::ReadFile(platform::JoinPath(filesDir, path), to); };
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Map = &map_;
    std::vector<u8> lui, textures, program;
    if (!read("DATA/UI/OV.LUI", lui) || !read("DATA/UI/OV_1.SSH", textures) || !read("DATA/FONTS/HUDFONT.SFN", hudFont_) || !read("DATA/FONTS/FEFONT.SFN", textFont_) || !read(kProgram, program)) {
      return fail("a file of the map is missing");
    }
    if (!ReadFont(hudFont_, numbers_, pictures_) || !ReadFont(textFont_, text_, pictures_)) return fail("a font can't be read");
    std::vector<u8> outlines[2];
    for (const auto& [font, path, to] : {std::tuple{&hudFont_, "DATA/FONTS/HUDFONT.SFN", &outlines[0]}, std::tuple{&textFont_, "DATA/FONTS/FEFONT.SFN", &outlines[1]}}) {
      (void)platform::ReadFile(games::common::VectorFontPath(platform::JoinPath(filesDir, path)), *to);
      pictures_.push_back(SharpLetters(*font));
    }
    pictures_.push_back(outlines[0].empty() ? Image() : SharpLetters(hudFont_, outlines[0]));
    pictures_.push_back(outlines[1].empty() ? Image() : SharpLetters(textFont_, outlines[1]));
    w.HUDFont = &numbers_, w.FEFont = &text_;
    if (!ReadTables(program, map_)) return fail("the map's places can't be read from the game's program");

    std::vector<games::common::ShapeImage> sheets;
    if (!Unpacked(textures, [&](std::span<const u8> bytes) { return games::common::ReadShapeFile(bytes, sheets); })) return fail("the map's pictures can't be read");
    const bool sound = Unpacked(lui, [&](std::span<const u8> bytes) {
      constexpr const char* kScreens[] = {"Map", "38session", "PDATemplate", "bganim1"};
      return FindElements(bytes, sheets, w.UI.mTextureBank) && ReadScreens(bytes, kScreens, w.UI);
    });
    if (!sound) return fail("the map's screens can't be read");

    for (size_t part = 0; part < mountain_.Mountain().size(); ++part) {
      const SceneThings::MountainPart& from = mountain_.Mountain()[part];
      if (from.location < 0 || from.location >= game::kMAX_LOCATIONS) continue;
      const size_t count = std::min<size_t>(from.sessions.size(), game::tHUDMap::kMostSessions);
      map_.NumSessions[from.location] = static_cast<int>(count);
      for (size_t i = 0; i < count; ++i) {
        const Vec3 at = from.sessions[i].at * 100.0f;
        map_.Sessions[from.location][i] = game::t3Vector(at.x, at.y, at.z);
        map_.HasSession[from.location][i] = from.sessions[i].there;
      }
    }

    // All it can come to say.
    const Words words(filesDir);
    locale_.Read(words);
    for (const char* name : {"kT_240SelectPeak", "kT_FESelFREvent", "kT_MAPTransArea", "kT_CMNYes", "kT_CMNHELPStations", "kT_CMNStateFreeRide", "kT_cmnRaceCaps", "kT_cmnSlopeCaps", "kT_cmnBigAirCaps",
                             "kT_cmnPipeCaps", "kT_CMNTopOfRun", "kT_CMNBottomOfRun", "kT_MAPSessionPt"}) {
      locale_.getStringByHash(game::GetHashValue32(name));
    }
    for (const auto& peak : map_.FreerideLocations) {
      for (const game::tMapLocation& l : peak) locale_.getStringByHash(game::GetHashValue32(l.eventDescriptionStr));
    }
    for (const game::tUIScreenData& screen : w.UI.Screens) locale_.Remember(screen.mData);

    // Once to see which pictures it takes; the maps themselves are files of their own.
    w.UI.setFontInterface(&fonts_), w.UI.setInput(&presses_), w.UI.setLocaleInterface(&locale_), w.UI.setSoundInterface(&sound_);
    fonts_.setFont(0, &text_), fonts_.setFont(1, &numbers_);
    std::fill(std::begin(map_.LocationTextures), std::end(map_.LocationTextures), -1);
    for (const char* page : {kTransport, kSessions}) {
      Open(page, {});
      w.UI.update();
      if (!shown_ || !shown_->mpScreen) return fail("the game has other map screens");
      Close();
    }
    KeepUsed(w.UI.mTextureBank, sheets, pictures_);
    games::common::EaArchive archive;
    if (std::string why; !archive.Open(platform::JoinPath(filesDir, "DATA/UI/MAPGFX.BIG"), &why)) return fail("the map's pictures can't be read: " + why);
    const auto add = [&](const std::string& name) {
      std::vector<u8> bytes;
      std::vector<games::common::ShapeImage> shapes;
      const auto* const file = archive.Find(name + ".ssh");
      if (!file || !archive.Read(*file, bytes) || !games::common::ReadShapeFile(bytes, shapes) || shapes.empty() || shapes.front().image.Empty()) return -1;
      pictures_.push_back(std::move(shapes.front().image));
      if (shapes.front().storedAlpha) Widen(pictures_.back());
      return static_cast<int>(pictures_.size() - 1);
    };
    map_.PeaksTexture = add("map_mtn");
    for (int peak = 0; peak < 3; ++peak) map_.PeakTextures[peak] = add(std::format("map_peak{}", "ABC"[peak]));
    for (const game::tBEPictureDB& p : map_.Pictures) map_.LocationTextures[p.iLocationID] = add(p.strFileName);
    if (map_.PeaksTexture < 0) return fail("the map's pictures are missing");
    locale_.Done();
    return true;
  }

  const char* GameId() const override { return "ssx3"; }
  std::vector<Page> Pages() const override { return {{kTransport, "Transport"}, {kSessions, "Session points"}}; }
  const std::vector<Image>& Pictures() const override { return pictures_; }
  void SetLook(std::span<const std::string> on) override { letters_ = ea::ChosenFonts(on); }

  bool Open(std::string_view page, Vec3 at) override { return OpenAs(page, at, game::kMAPSTYLE_TRANSPORT); }
  bool OpenAtTheEnd(Vec3 at) override { return OpenAs(kTransport, at, game::kMAPSTYLE_EOE_TRANSPORT); }

  void Close() override {
    game::HUDWorld = world_.get();
    game::cUIStateStack& stack = *world_->UI.getStateStack();
    if (auto* frame = static_cast<game::cUIState*>(stack.mExplicitStack.first())) frame->setExplicit(false);
    stack.destroyStates();
    shown_ = nullptr;
    presses_.Clear();
  }
  bool Up() const override { return shown_ != nullptr; }
  void Press(online::HudKey key) override { presses_.Press(key); }

  void Step() override {
    if (!shown_) return;
    game::HUDWorld = world_.get();
    world_->UI.update();
    presses_.Clear();
    if (map_.Left || map_.NextLocation >= 0) Close();
  }

  std::optional<Place> TakePlace() override {
    const int location = std::exchange(map_.NextLocation, -1);
    if (location < 0) return std::nullopt;
    for (const SceneThings::MountainPart& part : mountain_.Mountain()) {
      if (part.location != location) continue;
      const size_t at = static_cast<size_t>(std::max(map_.NextSession, 1) - 1);
      if (at < part.sessions.size() && part.sessions[at].there) return Place{part.sessions[at].at, part.sessions[at].direction};
      for (const SceneThings::Session& s : part.sessions) {
        if (s.there) return Place{s.at, s.direction};
      }
    }
    return std::nullopt;
  }
  void TakeSounds(std::vector<i32>& out) override {
    out.insert(out.end(), world_->MenuSounds.begin(), world_->MenuSounds.end());
    world_->MenuSounds.clear();
  }

  void Draw(float width, std::vector<online::HudQuad>& out) const override {
    if (!shown_) return;
    const size_t first = out.size();
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = std::max(width - 640.0f, 0.0f) * 0.5f;
    w.Graphics.Quads.clear();
    w.UI.render2D();
    w.Graphics.State = {};
    TakeQuads(w, out);
    constexpr i32 kFonts = 2;  // the first pictures; the same with enlarged letters and with outlined ones come right after them
    for (size_t i = first; i < out.size(); ++i) {
      i32& picture = out[i].picture;
      if (picture < 0 || picture >= kFonts) continue;
      i32 kind = static_cast<i32>(letters_);
      while (kind > 0 && pictures_[static_cast<size_t>(picture + kFonts * kind)].Empty()) --kind;
      picture += kFonts * kind;
    }
  }

private:
  bool OpenAs(std::string_view page, Vec3 at, game::eMapStyle style) {
    if (page != kTransport && page != kSessions) return false;
    Close();
    game::cHUDWorld& w = *world_;
    map_.Location = std::clamp(mountain_.PartAt(at), 0, game::kMAX_LOCATIONS - 1);
    map_.Player = game::t3Vector(at.x * 100.0f, at.y * 100.0f, at.z * 100.0f);
    map_.Style = style;
    map_.NextLocation = -1, map_.NextSession = 1, map_.Left = false;
    w.UI.mStateStack.pushExplicit(new game::cPDATemplate(&w.UI));
    if (page == kTransport) shown_ = new game::cOVState_TRANSPORT(&w.UI);
    else shown_ = new game::cOVState_MAP(&w.UI);
    w.UI.getStateStack()->push(shown_);
    return true;
  }

  const SceneThings& mountain_;
  std::vector<Image> pictures_;
  std::vector<u8> hudFont_, textFont_;
  ea::Fonts letters_ = ea::Fonts::Vectorized;
  mutable game::cFont numbers_, text_;
  game::cUIFontInterface fonts_;
  Locale locale_;
  Presses presses_;
  game::cOVSound sound_;
  game::tHUDMap map_;
  std::unique_ptr<game::cHUDWorld> world_ = std::make_unique<game::cHUDWorld>();
  game::cUIState* shown_ = nullptr;  // the stack's
};

}  // namespace

int SceneThings::PartAt(Vec3 at) const {
  int nearest = location_;
  float least = 1e30f;
  for (const MountainPart& part : mountain_) {
    for (const std::vector<Vec3>& way : part.ways) {
      for (size_t i = 0; i + 1 < way.size(); ++i) {
        const Vec3 along = way[i + 1] - way[i], to = at - way[i];
        const float length = online::Dot(along, along), t = length > 0.0f ? std::clamp(online::Dot(to, along) / length, 0.0f, 1.0f) : 0.0f;
        const Vec3 off = to - along * t;
        if (const float away = online::Dot(off, off); away < least) least = away, nearest = part.location;
      }
    }
  }
  return nearest;
}

std::optional<SceneThings::Goal> SceneThings::GoalNear(Vec3 at, Vec3 start) const {
  Goal goal{-1, online::Length(at - start)};
  for (const MountainPart& part : mountain_) {
    for (const Session& s : part.sessions) {
      const float away = online::Length(at - s.at);
      if (s.there && away <= goal.away) goal = {part.location, away};  // rather than the race's own, for the same place
    }
  }
  return goal;
}

int SceneThings::LocationAt(Vec3 place) const {
  const std::optional<Goal> goal = GoalNear(place, place + Vec3{0.0f, 0.0f, 1e6f});
  return goal && goal->away < 1.0f ? goal->location : -1;
}

std::unique_ptr<online::CourseMap> SceneThings::LoadMap(std::string* error) const { return mountain_.empty() ? nullptr : MakeCourseMap(filesDir_, *this, error); }

std::unique_ptr<online::CourseMap> MakeCourseMap(const std::string& filesDir, const SceneThings& mountain, std::string* error) {
  auto map = std::make_unique<MountainMap>(mountain);
  if (!map->Load(filesDir, error)) return nullptr;
  return map;
}

}  // namespace ssx::online::ssx3
