// The screens where SSX Tricky's riders change their outfit and board (fe/fe3dstates_character.cpp: cFE3DStateCustomBody and
// cFE3DStateCustomBoard) for SSX Online: the menus' stage from the player's install, filmed by the game's own cameras, with
// the frame, the letters and the numbers laid out as fe/fe3dstate.cpp (createFrame, createScreen), fe/fe3ddialog.cpp and
// render/pictureman.cpp (placeFrontEndPictures) have them, and as the port has them on wide pictures (portWidenFrame).
#include "letters.h"
#include "riders.h"
#include "ssx/core/log.h"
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
constexpr Part kCross{20, 20, 207.5f, 43.5f, 62.5f, 226.5f, true}, kCircle{20, 20, 207.5f, 3.5f, 22.5f, 226.5f, true}, kSquare{20, 20, 207.5f, 23.5f, 42.5f, 226.5f, true};

constexpr Color kWhite(1, 1, 1, 1), kYellow(0.953f, 0.729f, 0.106f, 1), kPanel(0.1f, 0.1f, 0.1f, 0.88f), kGrey(0.8f, 0.8f, 0.8f, 1), kRed(0.8f, 0.1f, 0.1f, 1);
constexpr Color kFilled(1, 1, 0, 1), kMore(1, 0, 0, 1), kEmpty(0.2f, 0.2f, 0.2f, 1);  // cFE3DProgressBar

std::u16string Wide(std::string_view text) { return {text.begin(), text.end()}; }

class TrickyDressingRoom final : public online::DressingRoom {
public:
  TrickyDressingRoom(const std::string& filesDir, RiderFacts facts, tricky::Stage stage, size_t place)
      : facts_(std::move(facts)), own_(BoardsOf(facts_)), all_(EveryonesBoards(filesDir)), stage_(std::move(stage)), place_(place), title_(platform::JoinPath(filesDir, "DATA/FONTS/TITLE.SFN"), 1.4f, 1.3f, pictures_),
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

    // cFE3DCharacter::render: each has a place around the middle, as far from it as the first platform. The game shows their
    // neighbours too, which are left out to be ready sooner (the owner's decision).
    const Vec3 first = stage_.places[kPlatforms];
    const float angle = static_cast<float>(place_) * kPi / 6.0f + kPi / 2.0f, c = std::cos(angle), s = std::sin(angle);
    dressed_.place = {{c, s, 0.0f}, {-s, c, 0.0f}, {0.0f, 0.0f, 1.0f}, {}};
    dressed_.place.offset = dressed_.place.Direction({std::hypot(first.x, first.y), 0.0f, first.z});
    Film("select", true, false);
    if (!camera_) Film("modifyOutfit", false, false);
    SetLights();
  }

  bool Good(std::string* error) const {
    const char* const missing = !title_.Good() || !menu_.Good() ? "the menus' letters" : frame_ < 0 || buttons_ < 0 ? "the menus' pictures" : !camera_ ? "the menus' cameras" : nullptr;
    if (missing && error) *error = std::format("{} can't be read", missing);
    return !missing;
  }

  const Course* Stage() const override { return &stage_.course; }
  online::ThingsNow Things() const override { return things_; }
  Person Dressed() const override { return dressed_; }
  const std::vector<Image>& Pictures() const override { return pictures_; }
  bool OneByOne(i32 list) const override { return list == kSuitList || list == kBoardList; }

  // cFE3DCameraCombined::moveForBody and moveForBoard: into a list and back the same way.
  void Step(const View& now, float seconds) override {
    View view = now;
    // The mods' outfits and everybody's boards come down on the bar at the top, over the list of the game's own (the port's
    // cPortOutfitList).
    const i32 under = Under(now.list);
    if (under != now.list) {
      if (std::exchange(over_, now.list) != now.list) modFirst_ = 0;
      mods_.assign(now.entries.begin(), now.entries.end());
      const auto at = std::find_if(mods_.begin(), mods_.end(), [&](const online::Wardrobe::Entry& e) { return e.id == now.entry; });
      if (at != mods_.end()) modChosen_ = static_cast<int>(at - mods_.begin());
      modFirst_ = std::clamp(modFirst_, std::max(modChosen_ - kModsShown + 1, 0), modChosen_);
      view.list = under, view.entry = list_ == under ? entry_ : now.entry;
    } else if (bar_ <= kBar) {
      over_ = online::Wardrobe::kTop;
    }
    const float wanted = under != now.list ? kModTop + static_cast<float>(std::min<size_t>(mods_.size(), kModsShown)) * kModRow + 38.0f : kBar;
    constexpr float kSpeed = 14.0f * 60.0f;
    bar_ = now.list == online::Wardrobe::kTop ? kBar : bar_ + std::clamp(wanted - bar_, -kSpeed * seconds, kSpeed * seconds);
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

  online::CameraView Camera() const override { return camera_ ? camera_.At(at_) : online::CameraView{}; }

  void Draw(const View& now, std::vector<HudQuad>& out, std::vector<Spot>& spots) const override {
    View view = now;
    const bool open = Under(now.list) != now.list, listed = open || bar_ > kBar;
    if (open) view.list = Under(now.list);
    const float side = std::max(view.width - 640.0f, 0.0f) * 0.5f;  // beside a picture of 4:3
    const float away = 1.0f - in_;                                  // the panels come in from above and below
    const bool board = view.list == kBoardList, top = view.list == online::Wardrobe::kTop;
    const auto chosen = std::find_if(view.entries.begin(), view.entries.end(), [&](const online::Wardrobe::Entry& e) { return e.id == view.entry; });

    // createDialog: the plate behind the entries, which hangs from the top of the screen.
    constexpr float kRowGap = 4.0f, kListTop = 65.0f, kUnderList = 7.0f;  // a little higher than the game's, whose longer lists leave less of them to see
    const float row = title_.Height() + 2.0f + kRowGap;
    const float plate = top ? kListTop + row * static_cast<float>(view.entries.size()) + kUnderList + kDialogLeft.h * 0.5f : bar_;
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
    } else if (listed) {
      const int last = std::min(static_cast<int>(mods_.size()), modFirst_ + kModsShown);
      const auto inView = [&](int i) { return i >= modFirst_ && i < last && kModTop + static_cast<float>(i - modFirst_ + 1) * kModRow + 28.0f <= bar_; };
      for (int i = 0; i < static_cast<int>(mods_.size()); ++i) {
        const online::Wardrobe::Entry& e = mods_[static_cast<size_t>(i)];
        const float y = plateY + kModTop + static_cast<float>(i - modFirst_) * kModRow;  // those out of view too, or going up would skip to the first
        if (open) spots.push_back({Spot::Does::Entry, e.id, Vec2(320.0f + side - 160.0f, y), Vec2(320.0f, kModRow), i >= modFirst_ && i < last});
        if (!inView(i)) continue;
        const std::u16string text = Wide(e.name);
        const float full = title_.Width(text, 1.0f), scale = std::min(0.9f, 320.0f / std::max(full, 1.0f));
        title_.Draw(text, Vec2(320.0f + side - full * scale * 0.5f, y + (kModRow - title_.Height() * scale) * 0.5f), scale, i == modChosen_ ? Pulse() : kWhite, out);
      }
      if (modFirst_ > 0 && inView(modFirst_)) Upright(kPreviousArrow, Vec2(485.0f + side, plateY + kModTop + 4.0f), 18.0f, true, out);
      if (last < static_cast<int>(mods_.size()) && inView(last - 1)) Upright(kPreviousArrow, Vec2(485.0f + side, plateY + kModTop + static_cast<float>(kModsShown - 1) * kModRow + 4.0f), 18.0f, false, out);
    } else if (chosen != view.entries.end()) {
      const std::u16string text = Wide(!board && !view.mod.empty() ? view.mod : board && !view.board.empty() ? view.board : std::string_view(chosen->name));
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
    const auto button = [&](int number, const Part& part, const std::u16string& text, Spot::Does does) {
      constexpr float kIcon = 17.0f, kScale = 0.7f;
      const float at = y + 37.0f + static_cast<float>(number) * (kIcon + 3.0f), x = 595.0f + side * 2.0f, width = menu_.Width(text, kScale) + 2.0f;
      menu_.Draw(text, Vec2(x - width, at + (kIcon + 1.0f - menu_.Height() * kScale - 2.0f) * 0.5f), kScale, kWhite, out);
      Put(part, Vec2(x + 4.0f, at + 0.5f), Vec2(kIcon, kIcon), kWhite, out);
      out.back().button = does == Spot::Does::Accept ? online::HudButton::South : does == Spot::Does::Mods ? online::HudButton::West : online::HudButton::East;
      spots.push_back({does, does != Spot::Does::Mods ? view.entry : board ? online::kMoreBoards : online::Wardrobe::kMods, Vec2(x - width - 6.0f, at - 1.0f), Vec2(width + kIcon + 16.0f, kIcon + 3.0f)});
    };
    // The launcher goes back with circle, where the game has triangle.
    button(0, kCross, texts_.at(kSTRSelect), Spot::Does::Accept);
    button(1, kCircle, texts_.at(kSTRPrevious), Spot::Does::Back);
    if ((view.mods || board) && !top && !listed) button(2, kSquare, board ? u"More boards" : u"Mod outfits", Spot::Does::Mods);
    if (!board) return menu_.Draw(texts_.at(!top ? kFEHelp_UnlockedOutfit : view.entry == kBoardList ? kFEHelp_ModifyBoard : kFEHelp_ModifyOutfit), Vec2(20.0f, y + 37.0f), 0.8f, kYellow, out);
    const Outfit worn = Outfit::Read(view.outfit).value_or(Outfit{});
    const online::RiddenBoard rides = online::FindBoard(own_, worn.board, worn.other, all_, {});
    RiderFacts::Board shown = facts_.boards[static_cast<size_t>(rides.stats)];
    shown.kind = static_cast<RiderFacts::Kind>(rides.type);
    Board(shown, view.abilities, side, y, out);
  }

private:
  // The game's own list that another one comes down over; any other list itself.
  static i32 Under(i32 list) { return list == online::Wardrobe::kMods ? kSuitList : online::MoreBoards::Has(list) ? kBoardList : list; }

  // cFE3DStateCustomBoard::showBoard: what the rider has with it in the event that is chosen.
  void Board(const RiderFacts::Board& board, float abilities, float side, float y, std::vector<HudQuad>& out) const {
    menu_.Draw(texts_.at(board.kind == RiderFacts::Freestyle ? kCharBoardFreestyle : board.kind == RiderFacts::Alpine ? kCharBoardAlpine : kCharBoardBX), Vec2(20.0f + side, y + 18.0f), 0.8f, kWhite, out);
    constexpr TextId kNames[] = {kCharTitleEdging, kCharTitleSpeed, kCharTitleStability, kCharTitleTricks};
    constexpr float kScale = 0.7f, kEach = 5.0f, kHigh = 10.0f;
    for (size_t i = 0; i < std::size(kNames); ++i) {
      const float middle = y + 45.0f + static_cast<float>(i) * 15.0f, textY = middle - menu_.Height() * kScale * 0.5f, x = 178.0f + side;
      const std::u16string& name = texts_.at(kNames[i]);
      menu_.Draw(name, Vec2(168.0f + side - menu_.Width(name, kScale), textY), kScale, kWhite, out);
      const int all = facts_.most[i] + board.more[i], has = facts_.Has(i, abilities), more = std::min(has + board.more[i], all);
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

  // An arrow that points left, turned to point up or down.
  void Upright(const Part& part, Vec2 at, float size, bool up, std::vector<HudQuad>& out) const {
    const float l = part.left / 256.0f, r = part.right / 256.0f, t = part.top / 256.0f, b = part.bottom / 256.0f;
    const Vec2 corners[] = {at, at + Vec2(size, 0), at + Vec2(size, size), at + Vec2(0, size)};
    const Vec2 upwards[] = {{l, b}, {l, t}, {r, t}, {r, b}}, down[] = {{r, b}, {r, t}, {l, t}, {l, b}};
    const Vec2* const uv = up ? upwards : down;
    for (const auto& [i, j, k] : {std::array<size_t, 3>{0, 1, 2}, std::array<size_t, 3>{0, 2, 3}}) {
      HudQuad& q = out.emplace_back(HudQuad{.picture = frame_, .colour = kWhite, .shape = HudQuad::Shape::Triangle});
      q.points[0] = corners[i], q.points[1] = corners[j], q.points[2] = corners[k];
      q.uv[0] = uv[i], q.uv[1] = uv[j], q.uv[2] = uv[k];
    }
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
    if (!camera_.Find(stage_, name)) return;
    lasts_ = camera_.Seconds();
    backwards_ = backwards;
    at_ = end || backwards ? lasts_ : 0.0f;
  }

  void SetLights() {
    const online::CameraView view = Camera();
    const Vec3 ahead = view.Forward(), right = view.Right(), up = online::Cross(right, ahead);
    dressed_.light = MenuLight(true, right, up, ahead);
  }

  RiderFacts facts_;
  online::RiderBoards own_;
  std::vector<online::RiderBoards> all_;
  i32 over_ = online::Wardrobe::kTop;  // which list is on the bar, or was last
  tricky::Stage stage_;
  size_t place_;  // of kPlaces
  std::vector<Image> pictures_;
  Letters title_, menu_;  // after the pictures, which get theirs
  i32 frame_ = -1, buttons_ = -1;
  std::map<u32, std::u16string> texts_;
  online::ThingsNow things_;
  Person dressed_;

  StageCamera camera_;
  float at_ = 0.0f, lasts_ = 0.0f;  // seconds along its way
  bool backwards_ = false;
  i32 list_ = online::Wardrobe::kTop, entry_ = online::Wardrobe::kTop;
  static constexpr int kModsShown = 5;
  static constexpr float kModTop = 60.0f, kModRow = 25.0f, kBar = 105.0f;
  std::vector<online::Wardrobe::Entry> mods_;  // as last seen: the bar goes up with them
  int modChosen_ = 0, modFirst_ = 0;
  float bar_ = kBar;  // how far down it is
  bool forward_ = false;
  float pressed_ = 0.0f, in_ = 0.0f, time_ = 0.0f;
};

}  // namespace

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
