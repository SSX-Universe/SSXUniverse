// SSX (2000)'s own screen for dressing its riders (fe/fe3dtrackselectscreen.cpp: cFE3DCharCustScreen::onInput), for SSX Online:
// what the cursor is on and what has been pressed. hud/charcust.cpp draws it, standing.cpp puts the rider and the board into it.
#include "hud/charcust.h"
#include "riders.h"
#include "ssx/online/dressing_room.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

class RiderScreen final : public online::DressingRoom {
public:
  RiderScreen(std::unique_ptr<CharCustScreen> screen, RiderFacts facts, std::vector<online::RiderBoards> all)
      : screen_(std::move(screen)), facts_(std::move(facts)), own_(BoardsOf(facts_)), all_(std::move(all)) {}

  const std::vector<Image>& Pictures() const override { return screen_->Pictures(); }
  bool OneByOne(i32 list) const override { return list == kSuitList || list == kBoardList; }
  i32 Layer() const override { return CharCustScreen::kRiderLayer; }

  void Step(const View& view, float seconds) override {
    due_ = std::min(due_ + seconds, 1.0f);
    const int ticks = static_cast<int>(due_ * 60.0f);
    due_ -= static_cast<float>(ticks) / 60.0f;
    state_.tick = (state_.tick + ticks) % kStartsAgain;
    if (ticks > 0 && state_.tick < ticks) state_.pulseTick = state_.leftUntil = state_.rightUntil = 0;

    using Cursor = CharCustScreen::Cursor;
    // The mods' outfits and everybody's boards come over the game's own.
    const bool over = view.list == online::Wardrobe::kMods || online::MoreBoards::Has(view.list);
    const i32 on = view.list == online::Wardrobe::kTop ? view.entry : view.list == online::Wardrobe::kMods ? kSuitList : over ? kBoardList : view.list;
    const Cursor cursor = on == kBoardList ? Cursor::Board : on == kSuitList ? Cursor::Outfit : Cursor::Accept;
    if (cursor != std::exchange(state_.cursor, cursor)) state_.pulseTick = state_.tick;
    state_.choosing = OneByOne(view.list);
    // The arrow of the way that was pressed is red for a moment.
    if (view.list == list_ && state_.choosing && view.entry != entry_) {
      constexpr int kRed = 0x18;
      state_.leftUntil = view.entry < entry_ ? state_.tick + kRed : 0;
      state_.rightUntil = view.entry > entry_ ? state_.tick + kRed : 0;
    }
    if (view.list != list_) state_.modFirst = 0;
    list_ = view.list, entry_ = view.entry;
    state_.mods = !over && ((view.mods && state_.cursor == Cursor::Outfit) || state_.cursor == Cursor::Board);
    state_.modList.clear();
    if (!over) return;
    for (size_t i = 0; i < view.entries.size(); ++i) {
      const online::Wardrobe::Entry& e = view.entries[i];
      state_.modList.push_back(e.id >= online::kModBoards && !e.note.empty() && !e.name.ends_with(')') ? std::format("{} ({})", e.name, e.note) : e.name);  // the game's own names say the type
      if (view.entries[i].id == view.entry) state_.modChosen = static_cast<int>(i);
    }
    state_.modChosen = std::min(state_.modChosen, std::max(static_cast<int>(view.entries.size()) - 1, 0));
    state_.modFirst = std::clamp(state_.modFirst, std::max(state_.modChosen - CharCustScreen::kModsShown + 1, 0), state_.modChosen);
  }

  void Draw(const View& view, std::vector<online::HudQuad>& out, std::vector<Spot>& spots) const override {
    CharCustScreen::State state = state_;
    state.width = view.width, state.abilities = view.abilities;
    const Outfit worn = Outfit::Read(view.outfit).value_or(Outfit{});
    const online::RiddenBoard rides = online::FindBoard(own_, worn.board, worn.other, all_, {});
    state.board = facts_.boards[static_cast<size_t>(rides.stats)];
    state.board.kind = static_cast<BoardKind>(rides.type);
    if (!view.board.empty()) state.board.name = view.board;
    screen_->Draw(state, out);

    using Cursor = CharCustScreen::Cursor;
    const auto add = [&](Spot::Does does, i32 entry, const Rect& at) { spots.push_back({does, entry, Vec2(at.x, at.y), Vec2(at.w, at.h)}); };
    if (!state.modList.empty()) {
      for (int i = 0; i < static_cast<int>(std::min(view.entries.size(), state.modList.size())); ++i) {
        const int line = i - state.modFirst;  // those out of view too, or going up would skip to the first
        const Rect at = screen_->ModRow(state, line);
        spots.push_back({Spot::Does::Entry, view.entries[static_cast<size_t>(i)].id, Vec2(at.x, at.y), Vec2(at.w, at.h), line >= 0 && line < CharCustScreen::kModsShown});
      }
    } else if (state.choosing) {
      // Beside what is changed: the rider's arrows are at the left of the screen, the board's next to it.
      const float middle = view.width * 0.5f;
      const Rect all = state.cursor == Cursor::Outfit ? Rect(middle - 320.0f, 150.0f, 180.0f, 230.0f) : Rect(middle - 170.0f, 150.0f, 100.0f, 230.0f);
      add(Spot::Does::Previous, {}, Rect(all.x, all.y, all.w * 0.5f, all.h));
      add(Spot::Does::Next, {}, Rect(all.x + all.w * 0.5f, all.y, all.w * 0.5f, all.h));
    } else {
      add(Spot::Does::Leave, kLeave, screen_->Icon(state, Cursor::Accept));
      for (const online::Wardrobe::Entry& e : view.entries) add(Spot::Does::Entry, e.id, screen_->Icon(state, e.id == kBoardList ? Cursor::Board : Cursor::Outfit));
    }
    add(Spot::Does::Accept, {}, screen_->Prompt(state, false));
    add(Spot::Does::Back, {}, screen_->Prompt(state, true));
    if (state.mods) add(Spot::Does::Mods, state.cursor == Cursor::Board ? online::kMoreBoards : online::Wardrobe::kMods, screen_->ModPrompt(state));
  }

private:
  static constexpr int kStartsAgain = 3600 * 60;  // ticks: all that moves here fits into this without a jump

  std::unique_ptr<CharCustScreen> screen_;
  RiderFacts facts_;
  online::RiderBoards own_;
  std::vector<online::RiderBoards> all_;
  CharCustScreen::State state_;
  float due_ = 0.0f;
  i32 list_ = online::Wardrobe::kTop, entry_ = online::Wardrobe::kTop;
};

}  // namespace

std::unique_ptr<online::DressingRoom> OpenDressingRoom(const std::string& filesDir, std::string_view key, std::string* error) {
  const std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  if (!facts) {
    if (error) *error = std::format("SSX (2000) has no rider {}", key);
    return nullptr;
  }
  std::unique_ptr<CharCustScreen> screen = MakeCharCustScreen(filesDir, *facts, PreviewOf(filesDir, facts->id).arrows, error);
  return screen ? std::make_unique<RiderScreen>(std::move(screen), *facts, EveryonesBoards(filesDir)) : nullptr;
}

}  // namespace ssx::online::ssx1
