// The screen where SSX 3's riders are dressed (fe/festatecharequip.cpp, over fe/festatetitle.cpp's background), for SSX Online:
// the game's own menu, from the player's install, with the wardrobe's lists in it. The rider and the board in it are where the
// game has them already (wardrobe.cpp).
#include "riders.h"
#include "screens.h"
#include "ssx/online/dressing_room.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ui_files.h"

#include "fe/festatecharequip.h"
#include "render/font.h"
#include "ui/uiinput.h"
#include "ui/uimenu.h"
#include "ui/uitext.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>

namespace ssx::online::ssx3 {
namespace {

constexpr float kStep = 1.0f / 60.0f;
constexpr int kMostAtOnce = 10;  // steps

// The font has one byte for each letter.
std::u16string Letters(std::string_view text) {
  const std::string plain = Plain(text);
  std::u16string out;
  for (const char c : plain) out += static_cast<char16_t>(static_cast<unsigned char>(c));
  return out;
}

class EquipScreen final : public online::DressingRoom {
public:
  ~EquipScreen() override { Close(); }

  bool Load(const std::string& filesDir, std::string_view key, std::span<const online::ModOutfit> mods, std::string* error) {
    const auto fail = [&](std::string why) {
      if (error) *error = std::move(why);
      return false;
    };
    const auto read = [&](const char* path, std::vector<u8>& to) { return platform::ReadFile(platform::JoinPath(filesDir, path), to); };
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    std::vector<u8> lui, textures;
    if (!read("DATA/UI/FE.LUI", lui) || !read("DATA/UI/FE_1.SSH", textures) || !read("DATA/FONTS/FEFONT.SFN", textFont_) || !read("DATA/FONTS/HUDFONT.SFN", hudFont_)) {
      return fail("a file of the front end is missing");
    }
    if (!ReadFont(hudFont_, numbers_, pictures_) || !ReadFont(textFont_, text_, pictures_)) return fail("a font can't be read");
    w.HUDFont = &numbers_, w.FEFont = &text_;
    std::vector<games::common::ShapeImage> sheets;
    if (!Unpacked(textures, [&](std::span<const u8> bytes) { return games::common::ReadShapeFile(bytes, sheets); })) return fail("the front end's pictures can't be read");
    const bool sound = Unpacked(lui, [&](std::span<const u8> bytes) {
      constexpr const char* kScreens[] = {"snowanim", "12equ_char"};
      return FindElements(bytes, sheets, w.UI.mTextureBank) && ReadScreens(bytes, kScreens, w.UI);
    });
    if (!sound) return fail("the front end's screens can't be read");
    const Words words(filesDir);
    locale_.Read(words);

    // Once to see which pictures it takes.
    if (!Open()) return fail("the front end has another equipment screen");
    Close();
    KeepUsed(w.UI.mTextureBank, sheets, pictures_);
    firstIcon_ = static_cast<i32>(pictures_.size());
    ClothesPictures icons = ReadClothesPictures(filesDir, key, mods);  // as Wardrobe::Pictures has them
    std::move(icons.pictures.begin(), icons.pictures.end(), std::back_inserter(pictures_));
    Open();
    // It takes its keys once it has come up.
    for (int i = 0; i < kLongestOpening && !equip_->mpMenu->isFocused(); ++i) w.UI.update();
    if (!equip_->mpMenu->isFocused()) return fail("the equipment screen doesn't open");
    // All it can come to say.
    for (const game::tUIScreenData& screen : w.UI.Screens) locale_.Remember(screen.mData);
    game::tEquipItem folder{.mName = u"-", .mFolder = true}, worn{.mName = u"-", .mEquipped = true}, not_{.mName = u"-"}, never{.mName = u"-", .mFits = false};
    for (const std::vector<game::tEquipItem>& items : {std::vector{folder}, std::vector{worn}, std::vector{not_}, std::vector{never}, std::vector<game::tEquipItem>{}}) {
      equip_->openList({}, items);
      w.UI.update();
      w.UI.render2D();
    }
    Close();
    Open();
    locale_.Done();
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  bool OneByOne(i32) const override { return false; }
  float MenuEnds() const override { return 0.42f; }
  i32 Layer() const override { return 0x11; }  // cFERider::mDrawLayer while they are dressed

  void Step(const View& view, float seconds) override {
    game::HUDWorld = world_.get();
    world_->Margin = Margin(view);
    Show(view);
    due_ = std::min(due_ + seconds, kStep * kMostAtOnce);
    for (; due_ >= kStep; due_ -= kStep) world_->UI.update();
  }

  void Draw(const View& view, std::vector<online::HudQuad>& out, std::vector<Spot>& spots) const override {
    game::cHUDWorld& w = *world_;
    game::HUDWorld = &w;
    w.Margin = Margin(view);
    Show(view);
    w.Graphics.Quads.clear();
    w.UI.render2D();
    w.Graphics.State = {};
    TakeQuads(w, out);

    const Rect first = Around(*equip_->mpBoltNameWidgets[0]), second = Around(*equip_->mpBoltNameWidgets[1]);
    const float apart = std::max(second.y - first.y, 1.0f), right = first.x + first.w + 30.0f;  // with the boxes
    const int offset = equip_->mpMenu->mScrollItemOffset;
    for (size_t i = 0; i < view.entries.size(); ++i) {
      const int row = static_cast<int>(i) - offset;
      spots.push_back({Spot::Does::Entry, view.entries[i].id, Vec2(0.0f, first.y + first.h * 0.5f + apart * (static_cast<float>(row) - 0.5f)), Vec2(right, apart), row >= 0 && row < kRows});
    }
    constexpr float kArrow = 26.0f;
    spots.push_back({Spot::Does::Previous, {}, Vec2(right - 25.0f, first.y - kArrow), Vec2(kArrow, kArrow)});
    spots.push_back({Spot::Does::Next, {}, Vec2(right - 25.0f, first.y + apart * kRows - 7.0f), Vec2(kArrow, kArrow)});
    for (const auto& [text, does] : {std::pair{equip_->mpSelectText, Spot::Does::Accept}, std::pair{equip_->mpPreviousText, Spot::Does::Back}}) {
      if (!text) continue;
      const Rect at = Around(*text);
      spots.push_back({does, {}, Vec2(at.x - 25.0f, at.y - 2.0f), Vec2(at.w + 30.0f, at.h + 4.0f)});  // with the button's picture
    }
  }

private:
  static constexpr int kRows = 6, kLongestOpening = 600;  // steps

  static float Margin(const View& view) { return std::max(view.width - 640.0f, 0.0f) * 0.5f; }

  bool Open() {
    game::cHUDWorld& w = *world_;
    w.UI.setFontInterface(&fonts_), w.UI.setInput(&nobody_), w.UI.setLocaleInterface(&locale_);
    fonts_.setFont(0, &text_), fonts_.setFont(1, &numbers_);
    auto* background = new game::cFEStateBackground(&w.UI);  // cRealFE::loadStartState; the stack owns it
    w.UI.getStateStack()->pushExplicit(background);
    equip_ = new game::cFEStateCharEquip(&w.UI);
    w.UI.getStateStack()->push(equip_);
    w.UI.update();
    return equip_->isComplete();
  }
  void Close() {
    game::HUDWorld = world_.get();
    game::cUIStateStack& stack = *world_->UI.getStateStack();
    if (auto* background = static_cast<game::cUIState*>(stack.mExplicitStack.first())) background->setExplicit(false);
    stack.destroyStates();
    equip_ = nullptr;
  }

  // Has the menu show what is chosen, as it isn't told of any button here.
  void Show(const View& view) const {
    std::vector<game::tEquipItem> items;
    int chosen = 0;
    for (const online::Wardrobe::Entry& e : view.entries) {
      if (e.id == view.entry) chosen = static_cast<int>(items.size());
      items.push_back({.mName = Letters(e.name), .mFolder = e.opens, .mEquipped = e.worn, .mFits = e.allowed, .mTextureID = e.picture < 0 ? -1 : firstIcon_ + e.picture});
      if (e.opens) headings_[e.id] = items.back().mName;
    }
    if (!shown_ || list_ != view.list) {
      const auto heading = headings_.find(view.list);
      equip_->openList(heading != headings_.end() && view.list != online::Wardrobe::kTop ? heading->second : std::u16string(), items);
    } else if (items != items_) {
      equip_->changeItems(items);
    }
    shown_ = true, list_ = view.list, items_ = std::move(items);
    equip_->select(chosen);
    equip_->mLoading = view.changing;
  }

  // Where a text is, with the margin of a wide picture.
  Rect Around(game::cUIText& text) const {
    game::t3Vector size, at;
    text.getTextExtent(size);
    text.getPosition(at);
    text.applyPivot(&at, size);
    const Vec2 from = Origin(text);
    return Rect(at.x + from.x + world_->Margin, at.y + from.y, size.x, size.y);
  }
  // What cUIGroup::render2D and cUIMenu::render2D add to where a thing in them is.
  static Vec2 Origin(game::cUIThing& thing) {
    game::cUIThing* parent = thing.getParent();
    if (!parent) return {};
    Vec2 from = Origin(*parent);
    from.x += parent->mPosition.x, from.y += parent->mPosition.y;
    if (parent->getType() != 0x13) from.x += game::portUIAnchorOffset(thing.mAttr.mAnchor, from.x + thing.mPosition.x);
    return from;
  }

  std::vector<u8> textFont_, hudFont_;  // which the fonts refer to
  std::vector<Image> pictures_;
  i32 firstIcon_ = 0;
  mutable game::cFont numbers_, text_;
  game::cUIFontInterface fonts_;
  game::cUIInput nobody_;
  Locale locale_;
  std::unique_ptr<game::cHUDWorld> world_ = std::make_unique<game::cHUDWorld>();
  game::cFEStateCharEquip* equip_ = nullptr;  // in the world's stack
  float due_ = 0.0f;
  // What the menu shows now.
  mutable bool shown_ = false;
  mutable i32 list_ = online::Wardrobe::kTop;
  mutable std::vector<game::tEquipItem> items_;
  mutable std::map<i32, std::u16string> headings_;
};

}  // namespace

std::unique_ptr<online::DressingRoom> LoadEquipScreen(const std::string& filesDir, std::string_view key, std::span<const online::ModOutfit> mods, std::string* error) {
  auto screen = std::make_unique<EquipScreen>();
  if (!screen->Load(filesDir, key, mods, error)) return nullptr;
  return screen;
}

}  // namespace ssx::online::ssx3
