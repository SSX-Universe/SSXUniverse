// The screens where SSX Tricky's riders change their outfit and board (fe/fe3dstates_character.cpp: cFE3DStateCustomBody and
// cFE3DStateCustomBoard) for SSX Online: the menus' stage from the player's install, filmed by the game's own cameras, with
// the frame, the letters and the numbers laid out as fe/fe3dstate.cpp (createFrame, createScreen), fe/fe3ddialog.cpp and
// render/pictureman.cpp (placeFrontEndPictures) have them, and as the port has them on wide pictures (portWidenFrame).
#include "bx/core/hashname.h"
#include "object/animrecord.h"
#include "object/keyframeanim.h"
#include "riders.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/online/bytes.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "stage.h"
#include "standing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>
#include <numbers>

namespace ssx::online::tricky {
namespace {

using online::HudQuad;
using online::Vec3;

constexpr float kPi = std::numbers::pi_v<float>;

// Around the stage's middle (kCharacterModelNames, kPlatformModelNames, kFrontEndCameraScripts, getCharacterAt). The names
// of a banner and a platform are followed by the one that is hidden.
struct StagePlace {
  const char* key;
  const char* camera;
};
constexpr std::array<StagePlace, 12> kPlaces{{{"mac", "Mac"}, {"kaori", "Kaori"}, {"psymon", "Psymon"}, {"brodi", "Brodi"}, {"eddie", "Eddie"}, {"elise", "Elise"}, {"marisol", "Marisol"}, {"seeiah", "Seeiah"},
                                              {"luther", "Luther"}, {"jp", "JP"}, {"zoe", "Zoe"}, {"moby", "Moby"}}};
constexpr const char* kStageThings[] = {
    "mdl_csMac_0",      "mdl_csKaori_0",    "mdl_csPsymon_0",   "mdl_csBrodi_0",    "mdl_csEddie_0",    "mdl_csElise_0",    "mdl_csMarisol_0",  "mdl_csSeeiah_0",   "mdl_csLuther_0",
    "mdl_csJp_0",       "mdl_csZoe_0",      "mdl_csMoby_0",     "mdl_Cplatform_01", "mdl_Cplatform_02", "mdl_Cplatform_03", "mdl_Cplatform_04", "mdl_Cplatform_05", "mdl_Cplatform_06",
    "mdl_Cplatform_07", "mdl_Cplatform_08", "mdl_Cplatform_09", "mdl_Cplatform_010", "mdl_Cplatform_011", "mdl_Cplatform_012", "mdl_csMarty_0"};
constexpr size_t kPlatforms = kPlaces.size(), kHiddenOne = 2 * kPlaces.size();

// The text ids the screens use (main/textids.h).
enum TextId : u32 {
  kCharBoardAlpine = 0x12,
  kCharBoardBX = 0x13,
  kCharBoardFreestyle = 0x14,
  kCharTitleEdging = 0x25,
  kCharTitleSpeed = 0x27,
  kCharTitleStability = 0x28,
  kCharTitleTricks = 0x29,
  kFETitleCustomizeBoard = 0xB5,
  kFETitleCustomizeOutfit = 0xB6,
  kSTRPrevious = 0x21A,
  kSTRSelect = 0x21D,
  kFEHelp_ModifyOutfit = 0xCAA,
  kFEHelp_UnlockedOutfit = 0xCAB,
  kFEHelp_ModifyBoard = 0xCB2,
  kFEBoard = 0xDFA,
  kFEOutfit = 0xE13,
};
// In case the player's language file can't be read.
constexpr std::pair<TextId, const char*> kPlainTexts[] = {
    {kCharBoardAlpine, "Alpine"}, {kCharBoardBX, "BX"}, {kCharBoardFreestyle, "Freestyle"}, {kCharTitleEdging, "EDGING:"}, {kCharTitleSpeed, "SPEED:"}, {kCharTitleStability, "STABILITY:"},
    {kCharTitleTricks, "TRICKS:"}, {kFETitleCustomizeBoard, "CUSTOMIZE BOARD"}, {kFETitleCustomizeOutfit, "CUSTOMIZE OUTFIT"}, {kSTRPrevious, "previous"}, {kSTRSelect, "select"},
    {kFEHelp_ModifyOutfit, "Change rider outfit."}, {kFEHelp_UnlockedOutfit, "Select current outfit."}, {kFEHelp_ModifyBoard, "Change rider board."}, {kFEBoard, "Board"}, {kFEOutfit, "Outfit"}};

// A part of a sheet of the front end's pictures: its size on the screen and where it is on the sheet, in its texels. Those
// whose left and right are swapped are mirrored.
struct Part {
  float w, h, top, left, right, bottom;
  bool buttons = false;  // on the sheet of the controller's
};
constexpr Part kPreviousArrow{24, 29, 140.5f, 170.5f, 193.5f, 168.5f}, kNextArrow{24, 29, 140.5f, 193.5f, 170.5f, 168.5f};
constexpr Part kTopEdgeLeft{256, 40, 48.5f, 0.5f, 255.5f, 87.5f}, kTopEdgeRight{256, 40, 48.5f, 255.5f, 0.5f, 87.5f};
constexpr Part kBottomEdgeLeft{256, 40, 87.5f, 0.5f, 255.5f, 48.5f}, kBottomEdgeRight{256, 40, 87.5f, 255.5f, 0.5f, 48.5f};
constexpr Part kBottomPanelLeft{256, 9, 8.5f, 0.5f, 255.5f, 0.5f}, kBottomPanelRight{256, 9, 8.5f, 255.5f, 0.5f, 0.5f};
constexpr Part kTopPanelLeft{256, 39, 9.5f, 0.5f, 255.5f, 47.5f}, kTopPanelRight{256, 39, 9.5f, 255.5f, 0.5f, 47.5f};
constexpr Part kDialogLeft{256, 42, 89.5f, 0.5f, 255.5f, 130.5f}, kDialogRight{256, 42, 89.5f, 255.5f, 0.5f, 130.5f};
constexpr Part kBarFilled{9, 11, 152.5f, 239.5f, 247.5f, 162.5f}, kBarEnd{7, 11, 152.5f, 249.5f, 255.5f, 162.5f}, kBarEmpty{1, 11, 152.5f, 248.5f, 248.5f, 162.5f};
constexpr Part kTitleEnd{29, 40, 138.5f, 139.5f, 167.5f, 177.5f}, kTitleBar{3, 40, 138.5f, 136.5f, 138.5f, 177.5f};
constexpr Part kCross{20, 20, 207.5f, 43.5f, 62.5f, 226.5f, true}, kTriangle{20, 20, 207.5f, 63.5f, 82.5f, 226.5f, true};

constexpr Color kWhite(1, 1, 1, 1), kYellow(0.953f, 0.729f, 0.106f, 1), kPanel(0.1f, 0.1f, 0.1f, 0.88f), kGrey(0.8f, 0.8f, 0.8f, 1), kRed(0.8f, 0.1f, 0.1f, 1);
constexpr Color kFilled(1, 1, 0, 1), kMore(1, 0, 0, 1), kEmpty(0.2f, 0.2f, 0.2f, 1);  // cFE3DProgressBar

std::u16string Wide(std::string_view text) { return {text.begin(), text.end()}; }

// One of the game's fonts (cFont), its letters made larger so that they are sharp on a large picture.
class Letters {
public:
  Letters(const std::string& path, float scaleX, float scaleY, std::vector<Image>& pictures) : scaleX_(scaleX), scaleY_(scaleY), picture_(static_cast<i32>(pictures.size())) {
    std::vector<u8> bytes;
    Image sheet;
    std::vector<games::common::EaGlyph> glyphs;
    if (!platform::ReadFile(path, bytes) || !games::common::ReadEaFont(bytes, sheet, glyphs)) return;
    games::common::EnlargeFont(sheet, glyphs, kLarger);
    for (const games::common::EaGlyph& g : glyphs) glyphs_.emplace(g.code, g), height_ = std::max(height_, static_cast<float>(g.yOffset + static_cast<int>(g.h)) / kLarger);
    size_ = Vec2(static_cast<float>(sheet.width), static_cast<float>(sheet.height));
    pictures.push_back(std::move(sheet));
  }
  bool Good() const { return !glyphs_.empty(); }
  float Height() const { return height_; }  // MaxCharHeight

  float Width(std::u16string_view text, float scale) const {
    float at = 0.0f, right = 0.0f;
    for (const char16_t c : text) {
      const auto found = glyphs_.find(c);
      if (found == glyphs_.end()) continue;
      const games::common::EaGlyph& g = found->second;
      right = std::max(right, at + static_cast<float>(g.xOffset + static_cast<int>(g.w)) * scale * scaleX_ / kLarger);
      at += static_cast<float>(g.advance) * scale * scaleX_ / kLarger;
    }
    return std::ceil(right);
  }
  // With the game's shadow (textShadowed).
  void Draw(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<HudQuad>& out) const {
    constexpr float kShadow = 2.0f;
    Line(text, at + Vec2(kShadow, kShadow), scale, Color(0, 0, 0, colour.a), out);
    Line(text, at, scale, colour, out);
  }

private:
  static constexpr int kLarger = 4;
  void Line(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<HudQuad>& out) const {
    const float x = scale * scaleX_ / kLarger, y = scale * scaleY_ / kLarger;
    for (const char16_t c : text) {
      const auto found = glyphs_.find(c);
      if (found == glyphs_.end()) continue;
      const games::common::EaGlyph& g = found->second;
      const Vec2 from(static_cast<float>(g.x), static_cast<float>(g.y)), size(static_cast<float>(g.w), static_cast<float>(g.h));
      out.push_back({.picture = picture_, .at = at + Vec2(static_cast<float>(g.xOffset) * x, static_cast<float>(g.yOffset) * y), .size = Vec2(size.x * x, size.y * y),
                     .from = Vec2(from.x / size_.x, from.y / size_.y), .to = Vec2((from.x + size.x) / size_.x, (from.y + size.y) / size_.y), .colour = colour});
      at.x += static_cast<float>(g.advance) * x;
    }
  }

  std::map<u32, games::common::EaGlyph> glyphs_;
  float scaleX_, scaleY_, height_ = 0.0f;
  Vec2 size_;
  i32 picture_;
};

class TrickyDressingRoom final : public online::DressingRoom {
public:
  TrickyDressingRoom(const std::string& filesDir, RiderFacts facts, tricky::Stage stage, size_t place)
      : facts_(std::move(facts)), stage_(std::move(stage)), place_(place), title_(platform::JoinPath(filesDir, "DATA/FONTS/TITLE.SFN"), 1.4f, 1.3f, pictures_),
        menu_(platform::JoinPath(filesDir, "DATA/FONTS/MENU.SFN"), 1.8f, 1.4f, pictures_) {
    std::vector<u8> bytes;
    if (std::vector<games::common::ShapeImage> shapes; platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/FE_1.SSH"), bytes) && games::common::ReadShapeFile(bytes, shapes)) {
      const auto take = [&](const char* name) {
        const games::common::ShapeImage* shape = games::common::FindShape(shapes, name);
        if (!shape || shape->image.Empty()) return i32{-1};
        pictures_.push_back(shape->image);
        if (shape->storedAlpha) online::WidenAlpha(pictures_.back());
        return static_cast<i32>(pictures_.size() - 1);
      };
      frame_ = take("fe_1"), buttons_ = take("ps2c");
    }
    std::vector<u8> language;
    (void)platform::ReadFile(platform::JoinPath(filesDir, "DATA/LANG/AMERICAN.LOC"), language);
    for (const auto& [id, plain] : kPlainTexts) {
      std::u16string own = LanguageText(language, id);
      texts_[id] = own.empty() ? Wide(plain) : std::move(own);
    }

    things_.things.resize(stage_.course.things.size());
    for (size_t i = 0; i < things_.things.size(); ++i) things_.things[i].shown = stage_.course.things[i].shown, things_.things[i].pieces = stage_.course.things[i].pieces;
    const auto thing = [&](size_t named) { return stage_.things[named] >= 0 ? &things_.things[static_cast<size_t>(stage_.things[named])] : nullptr; };
    for (size_t i = 0; i < kHiddenOne; ++i) {  // lit up for who is looked at (kTexFlipSignal_SetTexture)
      if (online::ThingNow* t = thing(i)) t->picture = i % kPlaces.size() == place_ ? 1 : 0;
    }
    if (online::ThingNow* t = thing(kHiddenOne)) t->shown = false;

    // cFE3DCharacter::render: each behind the last around the middle, as far from it as the first platform.
    const Vec3 first = stage_.places[kPlatforms];
    const auto person = [&](size_t i) {
      const float angle = static_cast<float>(i) * kPi / 6.0f + kPi / 2.0f, c = std::cos(angle), s = std::sin(angle);
      Person p{.characterId = std::format("tricky/rider/{}", kPlaces[i].key), .place = {{c, s, 0.0f}, {-s, c, 0.0f}, {0.0f, 0.0f, 1.0f}, {}}};
      p.place.offset = p.place.Direction({std::hypot(first.x, first.y), 0.0f, first.z});
      return p;
    };
    dressed_ = person(place_);
    for (const size_t beside : {size_t{1}, kPlaces.size() - 1, size_t{2}, kPlaces.size() - 2}) others_.push_back(person((place_ + beside) % kPlaces.size()));
    Film("select", true, false);
    if (!camera_) Film("modifyOutfit", false, false);
    SetLights();
  }

  bool Good(std::string* error) const {
    const char* const missing = !title_.Good() || !menu_.Good() ? "the menus' letters" : frame_ < 0 || buttons_ < 0 ? "the menus' pictures" : !camera_ ? "the menus' cameras" : nullptr;
    if (missing && error) *error = std::format("{} can't be read", missing);
    return !missing;
  }

  const Course& Stage() const override { return stage_.course; }
  const online::ThingsNow& Things() const override { return things_; }
  const Person& Dressed() const override { return dressed_; }
  std::span<const Person> Others() const override { return others_; }
  const std::vector<Image>& Pictures() const override { return pictures_; }
  bool OneByOne(i32 list) const override { return list != online::Wardrobe::kTop; }

  // cFE3DCameraCombined::moveForBody and moveForBoard: into a list and back the same way.
  void Step(const View& view, float seconds) override {
    if (view.list != list_) {
      if (list_ != online::Wardrobe::kTop) Film(list_ == kBoardList ? "modifyBoard" : "modifyOutfit", false, true);
      if (view.list != online::Wardrobe::kTop) Film(view.list == kBoardList ? "modifyBoard" : "modifyOutfit", false, false);
      list_ = view.list;
      in_ = 0.0f;
      entry_ = view.entry;
    }
    if (view.entry != entry_) {
      forward_ = view.entry > entry_, pressed_ = 1.0f;
      entry_ = view.entry;
    }
    pressed_ = std::max(pressed_ - seconds * 4.0f, 0.0f);  // 15 frames
    in_ = std::min(in_ + seconds * 2.0f, 1.0f);            // kFrontEndTweenFrames
    time_ = std::fmod(time_ + seconds, 60.0f);
    at_ = std::clamp(at_ + (backwards_ ? -seconds : seconds), 0.0f, lasts_);
    SetLights();
  }

  // cFE3DCameraScripted::render.
  online::CameraView Camera() const override {
    if (!camera_) return {};
    game::cCamAnimFrame frame;
    frame.setAnimRecord(camera_->Animation, 0.0f);
    frame.update(at_);
    game::t3Vector angles;
    game::t4Vector position;
    float focal = 0.0f;
    frame.getAngles(angles), frame.getPosition(position), frame.getFocalLength(focal);
    game::t4Matrix view = game::t4Matrix::Identity;
    view.Rows[1].Vector.Y = 0.0f, view.Rows[2].Vector.Y = 1.0f;
    view.Rows[1].Vector.Z = 1.0f, view.Rows[2].Vector.Z = 0.0f;
    view.rotate(game::t4Vector(1.0f, 0.0f, 0.0f, 0.0f), angles.Vector.X * kPi / 180.0f - kPi / 2.0f);
    view.rotate(game::t4Vector(0.0f, 0.0f, 1.0f, 0.0f), angles.Vector.Z * kPi / 180.0f);
    view.rotate(game::t4Vector(0.0f, 1.0f, 0.0f, 0.0f), angles.Vector.Y * kPi / 180.0f);
    // What it sees at its right, above it and before it are the columns.
    const auto column = [&](auto of) { return Vec3{of(view.Rows[0].Vector), of(view.Rows[1].Vector), of(view.Rows[2].Vector)}; };
    const Vec3 right = column([](const auto& v) { return v.X; }), up = column([](const auto& v) { return v.Y; }), ahead = column([](const auto& v) { return v.Z; });
    // The game takes the angle for half of the picture's width, which is 4:3 (SetViewportPerspective).
    const float half = focal > 0.0f ? std::atan(8.9979506f / focal) * 2.0f : kPi / 4.0f;
    online::CameraView out;
    out.position = Vec3{position.Vector.X, position.Vector.Y, position.Vector.Z} * 0.01f;
    out.yaw = std::atan2(ahead.y, ahead.x);
    out.pitch = std::asin(std::clamp(ahead.z, -1.0f, 1.0f));
    out.roll = std::atan2(-right.z, up.z);
    out.fieldOfView = 2.0f * std::atan(std::tan(std::clamp(half, 0.05f, 1.4f)) * 0.75f);
    return out;
  }

  void Draw(const View& view, std::vector<HudQuad>& out, std::vector<Spot>& spots) const override {
    const float side = std::max(view.width - 640.0f, 0.0f) * 0.5f;  // beside a picture of 4:3
    const float away = 1.0f - in_;                                  // the panels come in from above and below
    const bool board = view.list == kBoardList, top = view.list == online::Wardrobe::kTop;
    const auto chosen = std::find_if(view.entries.begin(), view.entries.end(), [&](const online::Wardrobe::Entry& e) { return e.id == view.entry; });

    // createDialog: the plate behind the entries, which hangs from the top of the screen.
    constexpr float kRowGap = 4.0f, kListTop = 68.0f;  // a little higher than the game's, whose longer lists leave less of them to see
    const float row = title_.Height() + 2.0f + kRowGap;
    const float plate = top ? kListTop + row * static_cast<float>(view.entries.size()) + kDialogLeft.h * 0.5f : 105.0f;
    const float plateY = -plate * away;
    {
      const float edge = kDialogLeft.h, overlap = edge * 0.16667f, inset = 320.0f * 0.35938f;
      out.push_back({.at = Vec2(0, plateY), .size = Vec2(view.width, plate - edge + overlap), .colour = kPanel});
      out.push_back({.at = Vec2(inset, plateY + plate - edge + overlap), .size = Vec2(view.width - inset * 2.0f, edge * 0.5f - overlap), .colour = kPanel});
      Halves(kDialogLeft, kDialogRight, plateY + plate - edge, edge, kWhite, side, out);
    }
    if (top) {
      for (size_t i = 0; i < view.entries.size(); ++i) {
        const online::Wardrobe::Entry& e = view.entries[i];
        const std::u16string text = e.id == kSuitList ? texts_.at(kFEOutfit) : e.id == kBoardList ? texts_.at(kFEBoard) : Wide(e.name);
        const float width = title_.Width(text, 1.0f), y = plateY + kListTop + row * static_cast<float>(i);
        title_.Draw(text, Vec2(320.0f + side - width * 0.5f, y), 1.0f, e.id == view.entry ? Pulse() : kWhite, out);
        spots.push_back({Spot::Does::Entry, e.id, Vec2(320.0f + side - 130.0f, y - kRowGap * 0.5f), Vec2(260.0f, row)});
      }
    } else if (chosen != view.entries.end()) {
      const std::u16string text = Wide(chosen->name);
      constexpr float kRoom = 320.0f;  // between the arrows
      const float width = title_.Width(text, 1.0f), scale = std::min(1.0f, kRoom / std::max(width, 1.0f)), y = plateY + 63.0f;
      title_.Draw(text, Vec2(320.0f + side - width * scale * 0.5f, y - title_.Height() * scale * 0.5f - 1.0f), scale, kYellow, out);
      constexpr float kArrow = 18.0f;
      const auto arrow = [&](const Part& part, float x, bool next, Spot::Does does) {
        const float red = forward_ == next ? pressed_ : 0.0f;
        const Color colour(std::lerp(1.0f, kRed.r, red), std::lerp(1.0f, kRed.g, red), std::lerp(1.0f, kRed.b, red), 1);
        Put(part, Vec2(x + side, y - kArrow * 0.5f + 2.0f), Vec2(kArrow, kArrow), colour, out);
        spots.push_back({does, chosen->id, Vec2(x + side - 16.0f, y - 20.0f), Vec2(kArrow + 32.0f, 44.0f)});
      };
      if (chosen != view.entries.begin()) arrow(kPreviousArrow, 138.0f, false, Spot::Does::Previous);
      if (chosen + 1 != view.entries.end()) arrow(kNextArrow, 485.0f, true, Spot::Does::Next);
    }

    // createFrame: the panel at the top, with the title on its bar.
    {
      const float y = -(kTopPanelLeft.h + kTopEdgeLeft.h) * away;
      Halves(kTopPanelLeft, kTopPanelRight, y, kTopPanelLeft.h, kWhite, side, out);
      Halves(kTopEdgeLeft, kTopEdgeRight, y + kTopPanelLeft.h, kTopEdgeLeft.h, kWhite, side, out);
      std::string name(view.name);
      std::transform(name.begin(), name.end(), name.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
      const std::u16string title = top ? Wide(name) : texts_.at(board ? kFETitleCustomizeBoard : kFETitleCustomizeOutfit);
      const float width = menu_.Width(title, 1.0f) + 2.0f + 20.0f, height = menu_.Height() + 2.0f + 27.0f;
      Put(kTitleBar, Vec2(0, y), Vec2(width, height), kGrey, out);
      Put(kTitleEnd, Vec2(width, y), Vec2(kTitleEnd.w, height), kGrey, out);
      menu_.Draw(title, Vec2(20.0f, y + 20.0f), 1.0f, kWhite, out);
    }

    // And the one at the bottom, with the buttons and what there is to say.
    constexpr float kBottom = 115.0f;  // finishList
    const float y = 480.0f - kBottom * in_;
    Halves(kBottomPanelLeft, kBottomPanelRight, y + kBottomEdgeLeft.h, kBottom - kBottomEdgeLeft.h, kGrey, side, out);
    Halves(kBottomEdgeLeft, kBottomEdgeRight, y, kBottomEdgeLeft.h, kGrey, side, out);
    const auto button = [&](int number, const Part& part, TextId id, Spot::Does does) {
      constexpr float kIcon = 17.0f, kScale = 0.7f;
      const float at = y + 37.0f + static_cast<float>(number) * (kIcon + 3.0f), x = 595.0f + side * 2.0f, width = menu_.Width(texts_.at(id), kScale) + 2.0f;
      menu_.Draw(texts_.at(id), Vec2(x - width, at + (kIcon + 1.0f - menu_.Height() * kScale - 2.0f) * 0.5f), kScale, kWhite, out);
      Put(part, Vec2(x + 4.0f, at + 0.5f), Vec2(kIcon, kIcon), kWhite, out);
      spots.push_back({does, view.entry, Vec2(x - width - 6.0f, at - 1.0f), Vec2(width + kIcon + 16.0f, kIcon + 3.0f)});
    };
    button(0, kCross, kSTRSelect, Spot::Does::Accept);
    button(1, kTriangle, kSTRPrevious, Spot::Does::Back);
    if (!board) return menu_.Draw(texts_.at(!top ? kFEHelp_UnlockedOutfit : view.entry == kBoardList ? kFEHelp_ModifyBoard : kFEHelp_ModifyOutfit), Vec2(20.0f, y + 37.0f), 0.8f, kYellow, out);
    if (chosen == view.entries.end()) return;
    const size_t number = static_cast<size_t>(std::clamp(chosen->id - kBoardList - 1, 0, kBoards - 1));
    Board(facts_.boards[number], side, y, out);
  }

private:
  // cFE3DStateCustomBoard::showBoard: what a rider who has only begun has with it.
  void Board(const RiderFacts::Board& board, float side, float y, std::vector<HudQuad>& out) const {
    menu_.Draw(texts_.at(board.kind == RiderFacts::Freestyle ? kCharBoardFreestyle : board.kind == RiderFacts::Alpine ? kCharBoardAlpine : kCharBoardBX), Vec2(20.0f + side, y + 18.0f), 0.8f, kWhite, out);
    constexpr TextId kNames[] = {kCharTitleEdging, kCharTitleSpeed, kCharTitleStability, kCharTitleTricks};
    constexpr float kScale = 0.7f, kEach = 5.0f, kHigh = 10.0f;
    for (size_t i = 0; i < std::size(kNames); ++i) {
      const float middle = y + 45.0f + static_cast<float>(i) * 15.0f, textY = middle - menu_.Height() * kScale * 0.5f, x = 178.0f + side;
      const std::u16string& name = texts_.at(kNames[i]);
      menu_.Draw(name, Vec2(168.0f + side - menu_.Width(name, kScale), textY), kScale, kWhite, out);
      const int all = facts_.most[i] + board.more[i], has = std::min(facts_.stats[i], all), more = std::min(has + board.more[i], all);
      const float width = static_cast<float>(all) * kEach;
      Put(kBarEmpty, Vec2(x, middle - kHigh * 0.5f), Vec2(width, kHigh), kEmpty, out);
      Put(kBarEnd, Vec2(x + width, middle - kHigh * 0.5f), Vec2(6.0f, kHigh), kEmpty, out);
      for (int k = 0; k < more; ++k) Put(kBarFilled, Vec2(x + static_cast<float>(k) * kEach, middle - kHigh * 0.5f), Vec2(kEach, kHigh), k < has ? kFilled : kMore, out);
      menu_.Draw(Wide(std::format("{}/{}", more, all)), Vec2(450.0f + side, textY), kScale, kWhite, out);
    }
  }

  // The colour of the chosen entry goes between white and orange (finishList).
  Color Pulse() const {
    const float part = 1.0f - std::abs(std::fmod(time_, 1.0f) * 2.0f - 1.0f);
    return Color(std::lerp(1.0f, kYellow.r, part), std::lerp(1.0f, kYellow.g, part), std::lerp(1.0f, kYellow.b, part), 1);
  }

  void Put(const Part& part, Vec2 at, Vec2 size, Color colour, std::vector<HudQuad>& out) const {
    constexpr float kSheet = 256.0f;
    out.push_back({.picture = part.buttons ? buttons_ : frame_, .at = at, .size = size, .from = Vec2(part.left / kSheet, part.top / kSheet), .to = Vec2(part.right / kSheet, part.bottom / kSheet), .colour = colour});
  }

  // The two halves of a piece across the whole screen, as wide as on a 4:3 one, with their inner columns carried on between.
  void Halves(const Part& left, const Part& right, float y, float height, Color colour, float side, std::vector<HudQuad>& out) const {
    Put(left, Vec2(0, y), Vec2(320, height), colour, out);
    Put(right, Vec2(320.0f + side * 2.0f, y), Vec2(320, height), colour, out);
    if (side <= 0.0f) return;
    Part column = left;
    column.left = column.right = left.right - (left.right - left.left) * 0.002f;
    Put(column, Vec2(320, y), Vec2(side * 2.0f, height), colour, out);
  }

  // Goes along a camera's way, or stays at its `end`.
  void Film(const char* what, bool end, bool backwards) {
    const std::string name = std::format("fecam_charSelect_{}{}Shape", what, kPlaces[place_].camera);
    const auto* camera = game::ps2_ptr_cast<const game::tPS2Camera*>(stage_.files->course.Play().Resolver.RefMan.findCameraByHash(game::bxStringHash(name.c_str())));
    if (!camera || !camera->Animation) return log::Warn("SSX Tricky: the menus' stage has no camera {}", name);
    camera_ = camera;
    lasts_ = std::clamp(camera->AnimLength / 30.0f, 0.0f, 60.0f);
    backwards_ = backwards;
    at_ = end || backwards ? lasts_ : 0.0f;
  }

  void SetLights() {
    const online::CameraView view = Camera();
    const Vec3 ahead = view.Forward(), right = view.Right(), up = online::Cross(right, ahead);
    dressed_.light = MenuLight(true, right, up, ahead);
    for (Person& p : others_) p.light = MenuLight(false, right, up, ahead);
  }

  RiderFacts facts_;
  tricky::Stage stage_;
  size_t place_;  // of kPlaces
  std::vector<Image> pictures_;
  Letters title_, menu_;  // after the pictures, which get theirs
  i32 frame_ = -1, buttons_ = -1;
  std::map<u32, std::u16string> texts_;
  online::ThingsNow things_;
  Person dressed_;
  std::vector<Person> others_;

  const game::tPS2Camera* camera_ = nullptr;
  float at_ = 0.0f, lasts_ = 0.0f;  // seconds along its way
  bool backwards_ = false;
  i32 list_ = online::Wardrobe::kTop, entry_ = online::Wardrobe::kTop;
  bool forward_ = false;
  float pressed_ = 0.0f, in_ = 0.0f, time_ = 0.0f;
};

}  // namespace

// The game's texts (*.LOC): a list of places, then what is there in 16-bit letters.
std::u16string LanguageText(std::span<const u8> file, u32 id) {
  const online::Bytes d(file);
  const size_t list = d.U32(0x10);
  std::u16string out;
  if (!d.Has(list, 16) || id >= d.U32(list + 12) || !d.Has(list + 16 + size_t{id} * 4, 4)) return out;
  constexpr size_t kLongest = 200;
  for (size_t at = list + d.U32(list + 16 + size_t{id} * 4); out.size() < kLongest && d.Has(at, 2) && d.U16(at) != 0; at += 2) out.push_back(static_cast<char16_t>(d.U16(at)));
  return out;
}

std::unique_ptr<online::DressingRoom> OpenDressingRoom(const std::string& filesDir, std::string_view key, std::string* error) {
  std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  const auto place = std::find_if(kPlaces.begin(), kPlaces.end(), [&](const StagePlace& p) { return key == p.key; });
  Stage stage;
  if (!facts || place == kPlaces.end()) {
    if (error) *error = std::format("SSX Tricky has no rider {}", key);
    return nullptr;
  }
  if (!LoadStage(filesDir, kStageThings, stage, error)) return nullptr;
  auto room = std::make_unique<TrickyDressingRoom>(filesDir, std::move(*facts), std::move(stage), static_cast<size_t>(place - kPlaces.begin()));
  if (!room->Good(error)) return nullptr;
  return room;
}

}  // namespace ssx::online::tricky
