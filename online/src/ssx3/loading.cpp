#include "loading.h"

#include "../ea/fonts.h"

#include "screens.h"
#include "ui_files.h"
#include "words.h"

#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/online/content_id.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include "bx/hashname.h"
#include "main/gameloadstate.h"
#include "render/font.h"
#include "ui/uiinput.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <iterator>
#include <tuple>
#include <utility>

namespace ssx::online::ssx3 {
namespace {

// In feet, by the location's number (cGameLoadState::widgetCreateQP).
constexpr int kLengths[] = {11155, 11450, 11024, 12664, 11647, 8071, 8150, 6664, 1499, 1447, 1681, 885, 1264, 1049, 10198, 11833, 9906};
constexpr int kDrops[] = {6946, 7755, 8316, 8910, 9438, 5115, 5610, 6105, 2805, 3465, 4224, 594, 825, 1023, 8910, 9405, 9966};

const game::tBELocationDB* Known(std::string_view code) {
  const auto at = std::find_if(std::begin(game::cBELibrary::locationDB), std::end(game::cBELibrary::locationDB), [&](const game::tBELocationDB& l) { return !code.empty() && code == l.fileName; });
  return at == std::end(game::cBELibrary::locationDB) ? nullptr : &*at;
}

int PeakOf(std::string_view code) { return code.size() == 5 && code.starts_with("PEAK") && code[4] >= '1' && code[4] <= '3' ? code[4] - '0' : 0; }

class NoInput final : public game::cUIInput {
public:
  bool isActive() override { return false; }
};

class Loading final : public online::LoadingScreen {
public:
  ~Loading() override { Close(); }

  bool Load(const std::string& filesDir, const online::LoadingEvent& event, std::string* error) {
    const auto fail = [&](std::string why) {
      if (error) *error = std::move(why);
      return false;
    };
    const auto read = [&](const std::string& path, std::vector<u8>& to) { return platform::ReadFile(platform::JoinPath(filesDir, path), to); };
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Load = &load_;
    std::vector<u8> lui, textures;
    if (!read("DATA/UI/GL.LUI", lui) || !read("DATA/UI/GL_1.SSH", textures) || !read("DATA/FONTS/HUDFONT.SFN", hudFont_) || !read("DATA/FONTS/FEFONT.SFN", textFont_)) return fail("a file of the loading screen is missing");
    if (!ReadFont(hudFont_, numbers_, pictures_) || !ReadFont(textFont_, text_, pictures_)) return fail("a font can't be read");
    std::vector<u8> outlines[2];
    for (const auto& [font, path, to] : {std::tuple{&hudFont_, "DATA/FONTS/HUDFONT.SFN", &outlines[0]}, std::tuple{&textFont_, "DATA/FONTS/FEFONT.SFN", &outlines[1]}}) {
      (void)platform::ReadFile(games::common::VectorFontPath(platform::JoinPath(filesDir, path)), *to);
      pictures_.push_back(SharpLetters(*font));
    }
    pictures_.push_back(outlines[0].empty() ? Image() : SharpLetters(hudFont_, outlines[0]));
    pictures_.push_back(outlines[1].empty() ? Image() : SharpLetters(textFont_, outlines[1]));
    w.HUDFont = &numbers_, w.FEFont = &text_;

    std::vector<games::common::ShapeImage> sheets;
    if (!Unpacked(textures, [&](std::span<const u8> bytes) { return games::common::ReadShapeFile(bytes, sheets); })) return fail("the loading screen's pictures can't be read");
    const bool sound = Unpacked(lui, [&](std::span<const u8> bytes) {
      constexpr const char* kScreens[] = {"99QPEvent"};
      return FindElements(bytes, sheets, w.UI.mTextureBank) && ReadScreens(bytes, kScreens, w.UI);
    });
    if (!sound) return fail("the loading screen can't be read");

    // What it says.
    const auto word = [](unsigned short (&to)[game::tHUDLoad::kLongest], const std::string& from) {
      const std::string plain = Plain(from);
      const size_t n = std::min<size_t>(plain.size(), game::tHUDLoad::kLongest - 1);
      for (size_t i = 0; i < n; ++i) to[i] = static_cast<u8>(plain[i]);
      to[n] = 0;
    };
    const bool own = online::ContentGame(event.courseId) == "ssx3";
    const std::string code = event.courseId.substr(event.courseId.rfind('/') + 1);
    word(load_.Location, event.facts.location.empty() || event.facts.location == event.course ? event.course : event.facts.location + "-" + event.course);
    word(load_.Drop, event.facts.drop), word(load_.Length, event.facts.length), word(load_.Rider, event.rider);
    load_.Difficulty = event.facts.level;
    // A pipe and a jump have events of their own in this game, which are ones for points.
    const std::string_view kind = own && code.size() == 4 ? std::string_view(code).substr(1, 2) : std::string_view();
    load_.Mode = event.kind == online::EventKind::Freeride ? game::kGAMEMODE_FREERIDE
                 : event.kind == online::EventKind::Race   ? game::kGAMEMODE_RACE
                 : kind == "BA"                             ? game::kGAMEMODE_BIGAIR
                 : kind == "HP"                             ? game::kGAMEMODE_HALFPIPE
                                                            : game::kGAMEMODE_SLOPESTYLE;
    const Words words(filesDir);
    locale_.Read(words);
    for (const game::tUIScreenData& screen : w.UI.Screens) locale_.Remember(screen.mData);

    // Once to see which pictures it takes; the course's is a file of its own.
    w.UI.setFontInterface(&fonts_), w.UI.setInput(&input_), w.UI.setLocaleInterface(&locale_);
    fonts_.setFont(0, &text_), fonts_.setFont(1, &numbers_);
    Begin();
    w.UI.update();
    if (!shown_->mpScreen) return fail("the game has another loading screen");
    Close();
    KeepUsed(w.UI.mTextureBank, sheets, pictures_);
    Image picture = own ? OwnPicture(filesDir, code) : Square(event.coursePicture);
    if (!picture.Empty()) load_.Picture = static_cast<int>(pictures_.size()), pictures_.push_back(std::move(picture));
    locale_.Done();
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  void SetLook(std::span<const std::string> on) override { letters_ = ea::ChosenFonts(on); }

  void Begin() override {
    Close();
    fade_ = 1.0f;
    shown_ = new game::cGameLoadState(&world_->UI);
    world_->UI.getStateStack()->push(shown_);
  }
  void Step(const View& v) override {
    if (!shown_) return;
    game::HUDWorld = world_.get();
    load_.Percent = static_cast<int>(std::clamp(v.done, 0.0f, 1.0f) * 100.0f);
    world_->UI.update();
    shown_->showPercent();
    shown_->showLoading(v.says.empty());
    fade_ = std::max(fade_ - 1.0f / 30.0f, 0.0f);
  }
  void Draw(const View& v, std::vector<online::HudQuad>& out) const override {
    if (!shown_) return;
    const size_t first = out.size();
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = std::max(v.width - 640.0f, 0.0f) * 0.5f;
    w.Graphics.Quads.clear();
    w.UI.render2D();
    if (!v.says.empty()) {
      w.Graphics.SetDrawLayer(19);
      text_.setScale(0.75f, 0.75f);  // in place of the game's word for it, as that is
      text_.Color = game::tARGB(1.0f, 0.0f, 0.0f, 0.0f);
      text_.righttext(616.0f, 424.0f, Plain(v.says).c_str());
    }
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
    if (fade_ > 0.0f) out.push_back({.at = {}, .size = Vec2(v.width, 480.0f), .colour = Color(0, 0, 0, fade_), .layer = 20});
  }

private:
  void Close() {
    game::HUDWorld = world_.get();
    world_->UI.getStateStack()->destroyStates();
    shown_ = nullptr;
  }

  // As that has it: other games' lists show wide pictures, which then lie over themselves, large and dark, rather than be stretched.
  static Image Square(const Image& from) {
    constexpr float kWide = 1.17f;  // the place it has on the screen
    constexpr u32 kSize = 512;
    if (from.Empty()) return {};
    const auto cut = std::clamp(static_cast<u32>(static_cast<float>(from.height) * kWide), 1u, from.width);
    if (from.width < from.height * 2) return Scaled(Crop(from, (from.width - cut) / 2, 0, cut, from.height), kSize, kSize);
    Image out = Scaled(Crop(from, from.width / 32, from.height / 16, from.height * 27 / 32, from.height * 27 / 32), kSize, kSize);  // its emblem, at the left
    for (size_t i = 0; i < out.rgba.size(); ++i) out.rgba[i] = i % 4 == 3 ? 255 : static_cast<u8>(out.rgba[i] * 3 / 10);
    const auto high = std::min(static_cast<u32>(static_cast<float>(kSize) * kWide * static_cast<float>(from.height) / static_cast<float>(from.width)), kSize);
    const Image whole = Scaled(from, kSize, high);
    const size_t top = size_t{(kSize - high) / 2} * kSize * 4;
    for (size_t i = 0; i < whole.rgba.size(); i += 4) {
      const u32 alpha = whole.rgba[i + 3];
      for (size_t c = 0; c < 3; ++c) out.rgba[top + i + c] = static_cast<u8>((whole.rgba[i + c] * alpha + out.rgba[top + i + c] * (255 - alpha)) / 255);
    }
    return out;
  }

  static Image OwnPicture(const std::string& filesDir, std::string_view code) {
    games::common::EaArchive archive;
    if (!archive.Open(platform::JoinPath(filesDir, "DATA/UI/COURSPIC.BIG"))) return {};
    // A whole peak has no picture, so it is that of its race track, without the name at the top.
    const int peak = PeakOf(code);
    const bool known = Known(code) != nullptr;
    const std::string_view of = known ? code : peak == 2 ? "CRA3" : peak == 3 ? "ERA5" : "ARA1";
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    const auto* const file = archive.Find(std::format("{}.ssh", of));
    if (!file || !archive.Read(*file, bytes) || !games::common::ReadShapeFile(bytes, shapes) || shapes.empty() || shapes.front().image.Empty()) return {};
    Image picture = std::move(shapes.front().image);
    if (shapes.front().storedAlpha) Widen(picture);
    if (!known) {
      const u32 top = picture.height / 5, high = picture.height * 3 / 4, wide = picture.width * 9 / 10;
      picture = Scaled(Crop(picture, picture.width / 20, top, wide, high), picture.width, picture.height);
    }
    return picture;
  }

  std::vector<Image> pictures_;
  std::vector<u8> hudFont_, textFont_;
  ea::Fonts letters_ = ea::Fonts::Vectorized;
  mutable game::cFont numbers_, text_;
  game::cUIFontInterface fonts_;
  Locale locale_;
  NoInput input_;
  game::tHUDLoad load_;
  std::unique_ptr<game::cHUDWorld> world_ = std::make_unique<game::cHUDWorld>();
  game::cGameLoadState* shown_ = nullptr;  // the stack's
  float fade_ = 1.0f;
};

}  // namespace

std::unique_ptr<online::LoadingScreen> MakeLoadingScreen(const std::string& filesDir, const online::LoadingEvent& event, std::string* error) {
  auto screen = std::make_unique<Loading>();
  if (!screen->Load(filesDir, event, error)) return nullptr;
  return screen;
}

online::CourseFacts FactsOf(const std::string& filesDir, std::string_view code) {
  const Words words(filesDir);
  online::CourseFacts out;
  const game::tBELocationDB* const location = Known(code);
  const int peak = location ? static_cast<int>(location->segmentID) - static_cast<int>(game::kPEAK_1) + 1 : PeakOf(code);
  if (peak >= 1 && peak <= 3) out.location = words.Find(std::format("kT_Peak{}name", peak));
  if (!location || location->locationID < 0 || static_cast<size_t>(location->locationID) >= std::size(kLengths)) return out;
  std::string feet = words.Find("kT_OVRCMNNumberOfFeet");
  const size_t number = feet.find("%d");
  const auto said = [&](int value) { return number == std::string::npos ? std::format("{} ft", value) : feet.substr(0, number) + std::to_string(value) + feet.substr(number + 2); };
  out.drop = said(kDrops[location->locationID]), out.length = said(kLengths[location->locationID]);
  constexpr const char* kLevels[] = {"Beginner", "Intermediate", "Expert"};
  if (location->difficulty >= 0 && location->difficulty < 3) out.level = location->difficulty, out.difficulty = kLevels[location->difficulty];
  return out;
}

}  // namespace ssx::online::ssx3
