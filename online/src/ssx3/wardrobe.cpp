#include "wardrobe.h"

#include "riders.h"
#include "ubers.h"
#include "words.h"

#include "common.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "animation/animsequencer.h"
#include "be/beintbagt.h"
#include "bx/math3d.h"
#include "confman/cmfe.h"
#include "confman/cmrender.h"
#include "eamath.h"
#include "visualfx/attachedemitterfx.h"
#include "visualfx/boltonfxinterface.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>

namespace ssx::online::ssx3 {
namespace game {
void updateAttachedEmitters(void* fx);  // as ai/rider.h has them
void updateBoltOnFX(void* fx);
}  // namespace game
namespace {


// After all the table's numbers: the list of grabs, then each grab's list, then the ubers in those, a hundred apart.
constexpr i32 kUbers = 1 << 16, kGrabs = kUbers + 1, kInGrabs = kUbers + 1000, kApart = 100;
// Where only some of them is seen (Wardrobe::ShowOnly): each region's list, and in those the shapes that a list's clothes come in.
constexpr i32 kRegionLists = 1 << 17, kStyles = kRegionLists + 100, kStylesApart = 100;
constexpr i32 kModPieces = 150000;  // the mods', up to online::kMoreBoards
struct UberEntry {
  int grab = -1, variant = -1;
};
// Which uber an entry is; nothing for any other.
UberEntry UberOf(i32 id) {
  const UberEntry e{(id - kInGrabs) / kApart, (id - kInGrabs) % kApart};
  return id >= kInGrabs && IsUber(e.grab, e.variant) ? e : UberEntry{};
}

class Equipment final : public online::Wardrobe {
public:
  Equipment(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& names, const online::OtherBoard& board, online::MoreBoards more, std::vector<online::ModOutfit> mods, const std::vector<std::string>& looks, bool onlyClothes, i32 painted)
      : clothes_(std::move(clothes)), rider_(rider), ubers_(ubers), pictures_(std::move(pictures)), more_(std::move(more)), other_(more_.Checked(board)), mods_(std::move(mods)), onlyClothes_(onlyClothes), painted_(painted) {
    const Words words(filesDir);
    for (const Piece& p : clothes_.Pieces()) {
      if (!p.IsList() || lists_.contains(p.id)) continue;
      const std::string name = words.Find(p.name);
      lists_[p.id] = name.empty() ? p.name.substr(p.name.rfind('_') + 1) : name;
    }
    for (size_t i = 0; i < names.size(); ++i) icons_.emplace(names[i], static_cast<i32>(i));
    std::erase_if(mods_, [&](const online::ModOutfit& m) {
      const Piece* const p = clothes_.Find(m.piece);
      return !p || !p->CanBePainted();
    });
    for (const std::string& id : looks) {
      const auto of = std::find_if(mods_.begin(), mods_.end(), [&](const online::ModOutfit& m) { return m.id == id; });
      if (of != mods_.end()) looks_ = With(clothes_, static_cast<size_t>(of - mods_.begin()));
    }
  }

  // cFEStateCharEquip::buildItemList
  std::vector<Entry> List(i32 id) const override {
    if (online::MoreBoards::Has(id)) return more_.List(id, 0, other_);
    if (shown_ && id == kTop) return ListShown();
    if (id >= kStyles) return ListStyle((id - kStyles) / kStylesApart, static_cast<size_t>((id - kStyles) % kStylesApart));
    if (id >= kRegionLists) return ListRegion(static_cast<size_t>(id - kRegionLists));
    if (id >= kUbers) return ListUbers(id);
    std::vector<const Piece*> found;
    for (const Piece& p : clothes_.Pieces()) {
      if (p.list == id && !p.name.empty() && (p.IsList() ? HasAny(p.id, 0) : Listed(p))) found.push_back(&p);
    }
    std::stable_sort(found.begin(), found.end(), [](const Piece* a, const Piece* b) { return a->order < b->order; });
    std::vector<Entry> entries;
    for (const Piece* p : found) {
      Entry& e = entries.emplace_back();
      e.id = p->id;
      if (p->IsList()) {
        e.opens = true;
        e.name = lists_.at(p->id);
        continue;
      }
      entries.pop_back();
      AddPiece(*p, entries);
    }
    if (id == kBoards && more_.Any()) {
      if (std::optional<Entry> ridden = more_.Ridden(other_)) entries.push_back(std::move(*ridden));
      entries.push_back(more_.Way());
    }
    if (id == kTop && !onlyClothes_) entries.push_back({.id = kUbers, .name = "Ubers", .opens = true});
    return entries;
  }

  void ShowOnly(const Shown& shown) override { shown_ = shown; }
  std::string Painting() const override {
    for (const Dresses& d : kDresses) {
      if (!shown_ || !shown_->regions[static_cast<size_t>(d.region)]) continue;
      for (const Piece& p : clothes_.Pieces()) {
        const std::vector<i32> within = clothes_.ListsIn(d.list);
        if (p.worn && p.CanBePainted() && (p.list == d.list || std::find(within.begin(), within.end(), p.list) != within.end())) return clothes_.Text() + online::kPaintedMark + std::to_string(p.id);
      }
    }
    return clothes_.Text();
  }
  bool WearMod(std::string_view id) override {
    const auto at = std::find_if(mods_.begin(), mods_.end(), [&](const online::ModOutfit& m) { return m.id == id; });
    const size_t number = static_cast<size_t>(at - mods_.begin());
    return at != mods_.end() && (std::find(looks_.begin(), looks_.end(), number) != looks_.end() || PressLook(number));
  }

  bool Press(i32 id) override {
    if (online::MoreBoards::Has(id)) {
      int own = 0;
      online::OtherBoard then = other_;
      if (!more_.Press(id, own, then) || (clothes_.Text() + UbersText(ubers_) + online::OtherBoardText(then, {}) + LooksText(looks_)).size() > kLongestOutfit) return false;
      other_ = std::move(then);
      return true;
    }
    if (id >= kModPieces) return PressLook(static_cast<size_t>(id - kModPieces));
    if (id >= kUbers) return ChooseUber(id);
    const Piece* p = clothes_.Find(id);
    if (!p || !Listed(*p)) return false;
    if (onlyClothes_) {
      if (!p->worn && !clothes_.Wear(id, true)) return false;
      painted_ = id;
      return true;
    }
    if (p->IsBoard() && !other_.None()) {  // their own again
      other_ = {};
      if (p->worn) return true;
    }
    std::vector<size_t> left = looks_;
    if (std::erase_if(left, [&](size_t i) { return mods_[i].piece == id; }) > 0) return looks_ = std::move(left), true;  // as the game has it again
    Clothes then = clothes_;
    return then.Wear(id, !p->worn) && Take(std::move(then), looks_);
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  std::string Outfit() const override { return onlyClothes_ ? clothes_.Text() + (painted_ >= 0 ? online::kPaintedMark + std::to_string(painted_) : std::string()) : clothes_.Text() + UbersText(ubers_) + online::OtherBoardText(other_, {}) + LooksText(looks_); }

private:
  void AddPiece(const Piece& p, std::vector<Entry>& entries) const {
    Entry& e = entries.emplace_back();
    e.id = p.id;
    e.name = p.name;
    const auto painted = std::find_if(looks_.begin(), looks_.end(), [&](size_t i) { return mods_[i].piece == p.id; });
    e.under = p.worn && ((p.IsBoard() && !other_.None()) || painted != looks_.end());
    e.worn = p.worn && !e.under;
    Clothes then = clothes_;  // cFEStateCharEquip::drawEquipRow tries it on as well
    e.allowed = then.Wear(p.id, !p.worn) || e.under;
    if (const auto icon = icons_.find(p.icon); icon != icons_.end()) e.picture = icon->second;
    if (onlyClothes_) e.worn = p.id == painted_, e.under = false, e.allowed |= p.worn;
    // What mods have painted over it comes after it.
    const Entry own = e;
    for (size_t i = 0; i < mods_.size(); ++i) {
      if (mods_[i].piece != p.id) continue;
      const auto icon = icons_.find(kModIcon + mods_[i].id);
      entries.push_back({.id = kModPieces + static_cast<i32>(i), .name = mods_[i].name, .picture = icon != icons_.end() ? icon->second : own.picture, .worn = painted != looks_.end() && *painted == i, .allowed = p.worn || own.allowed});
    }
  }

  // The table's lists that dress a region, which are the same for all riders. `styles`: clothes, that come in a few shapes with some
  // textures for each, which the game lists all in one.
  struct Dresses {
    online::Region region;
    i32 list;
    bool styles;
  };
  static constexpr Dresses kDresses[] = {{online::Region::Head, 0, false}, {online::Region::Top, 22, true}, {online::Region::Top, 24, false}, {online::Region::Hands, 23, true},
                                         {online::Region::Legs, 26, true}, {online::Region::Legs, 28, false}, {online::Region::Feet, 27, true}};

  // What is seen of them, without lists of only one thing.
  std::vector<Entry> ListShown() const {
    constexpr const char* kNames[online::kRegions] = {"Head", "Top", "Hands", "Legs", "Feet"};
    std::vector<Entry> entries;
    size_t only = 0;
    for (size_t r = 0; r < online::kRegions; ++r) {
      if (shown_->regions[r] && !ListRegion(r).empty()) entries.push_back({.id = kRegionLists + static_cast<i32>(r), .name = kNames[r], .opens = true}), only = r;
    }
    const std::vector<Entry> boards = shown_->board ? List(kBoards) : std::vector<Entry>();
    if (entries.empty()) return boards;
    if (entries.size() == 1 && boards.empty()) return ListRegion(only);
    if (!boards.empty()) entries.push_back({.id = kBoards, .name = lists_.contains(kBoards) ? lists_.at(kBoards) : "Boards", .opens = true});
    return entries;
  }

  std::vector<Entry> ListRegion(size_t region) const {
    std::vector<Entry> entries;
    for (const Dresses& d : kDresses) {
      if (static_cast<size_t>(d.region) != region) continue;
      if (!d.styles) {
        std::vector<Entry> rest = List(d.list);
        if (d.region != online::Region::Head && !rest.empty()) entries.push_back({.id = d.list, .name = lists_.at(d.list), .opens = true});
        else std::move(rest.begin(), rest.end(), std::back_inserter(entries));
        continue;
      }
      const std::vector<std::vector<const Piece*>> styles = Styles(d.list);
      for (size_t i = 0; i < styles.size(); ++i) {
        if (styles.size() == 1 || styles[i].size() == 1) {
          for (const Piece* p : styles[i]) AddPiece(*p, entries);
          continue;
        }
        const auto worn = std::find_if(styles[i].begin(), styles[i].end(), [](const Piece* p) { return p->worn; });
        Entry& e = entries.emplace_back();
        e.id = kStyles + d.list * kStylesApart + static_cast<i32>(i);
        e.opens = true;
        e.name = "Style " + std::to_string(i + 1) + (worn != styles[i].end() ? ": " + (*worn)->name : std::string());
        e.note = std::to_string(styles[i].size()) + " textures";
        if (const auto icon = icons_.find((worn != styles[i].end() ? *worn : styles[i].front())->icon); icon != icons_.end()) e.picture = icon->second;
      }
    }
    return entries;
  }

  std::vector<Entry> ListStyle(i32 list, size_t number) const {
    std::vector<Entry> entries;
    const std::vector<std::vector<const Piece*>> styles = Styles(list);
    for (size_t i = 0; number < styles.size() && i < styles[number].size(); ++i) AddPiece(*styles[number][i], entries);
    return entries;
  }

  // A list's clothes by the shape they are for: their textures' names are the same but for a number at the end, "mac_Suit_B02_$$$".
  std::vector<std::vector<const Piece*>> Styles(i32 list) const {
    std::vector<const Piece*> found;
    for (const Piece& p : clothes_.Pieces()) {
      if (p.list == list && !p.IsList() && Listed(p)) found.push_back(&p);
    }
    std::stable_sort(found.begin(), found.end(), [](const Piece* a, const Piece* b) { return a->order < b->order; });
    const auto shape = [](const Piece& p) {
      std::string name = p.texture.substr(0, p.texture.rfind('.'));
      size_t end = name.size();
      while (end > 0 && (name[end - 1] == '$' || name[end - 1] == '_')) --end;
      size_t from = end;
      while (from > 0 && name[from - 1] >= '0' && name[from - 1] <= '9') --from;
      return name.erase(from, end - from);
    };
    std::vector<std::vector<const Piece*>> styles;
    std::vector<std::string> shapes;
    for (const Piece* p : found) {
      std::string of = shape(*p);
      if (p->texture.empty()) {  // bare skin, which goes with the others of its kind
        const auto like = std::find_if(found.begin(), found.end(), [&](const Piece* o) { return o->parent == p->parent && !o->texture.empty(); });
        if (like != found.end()) of = shape(**like);
      }
      const size_t at = static_cast<size_t>(std::find(shapes.begin(), shapes.end(), of) - shapes.begin());
      if (at == shapes.size()) shapes.push_back(of), styles.emplace_back();
      styles[at].push_back(p);
    }
    return styles;
  }

  std::string LooksText(const std::vector<size_t>& looks) const {
    std::string text;
    for (const size_t i : looks) text += online::kModOutfitMark + mods_[i].id;
    return text;
  }
  bool Listed(const Piece& p) const { return onlyClothes_ ? p.CanBePainted() : p.CanBeChosen(); }
  // The painted pieces that are on with those clothes and one more of them: one for each that is worn.
  std::vector<size_t> With(const Clothes& clothes, std::optional<size_t> added) const {
    std::vector<size_t> looks = looks_;
    if (added) std::erase_if(looks, [&](size_t i) { return mods_[i].piece == mods_[*added].piece; }), looks.push_back(*added);
    std::erase_if(looks, [&](size_t i) { return !clothes.Find(mods_[i].piece)->worn; });
    return looks;
  }
  bool Take(Clothes then, const std::vector<size_t>& looks) {
    std::vector<size_t> on = looks;
    std::erase_if(on, [&](size_t i) { return !then.Find(mods_[i].piece)->worn; });
    if ((then.Text() + UbersText(ubers_) + online::OtherBoardText(other_, {}) + LooksText(on)).size() > kLongestOutfit) return false;
    clothes_ = std::move(then), looks_ = std::move(on);
    return true;
  }
  // Puts a painted piece on, over the game's, which everybody sees who hasn't the mod; or takes both off.
  bool PressLook(size_t number) {
    if (number >= mods_.size()) return false;
    Clothes then = clothes_;
    const i32 piece = mods_[number].piece;
    if (std::find(looks_.begin(), looks_.end(), number) != looks_.end()) return then.Wear(piece, false) && (!then.Find(piece)->worn ? Take(std::move(then), looks_) : (looks_ = Without(number), true));
    if (!clothes_.Find(piece)->worn && !then.Wear(piece, true)) return false;
    const std::vector<size_t> looks = With(then, number);
    return Take(std::move(then), looks);
  }
  std::vector<size_t> Without(size_t number) const {
    std::vector<size_t> left = looks_;
    std::erase(left, number);
    return left;
  }
  std::vector<Entry> ListUbers(i32 id) const {
    std::vector<Entry> entries;
    for (const int grab : UberGrabs()) {
      if (id == kUbers) entries.push_back({.id = kGrabs + grab, .name = GrabName(grab), .opens = true});
      if (id != kGrabs + grab) continue;
      const int chosen = ChosenUber(rider_, ubers_, grab);
      for (const UberName& uber : UbersFor(grab)) {
        entries.push_back({.id = kInGrabs + grab * kApart + uber.variant, .name = uber.name, .worn = uber.variant == chosen});
      }
    }
    return entries;
  }
  bool ChooseUber(i32 id) {
    const auto [grab, variant] = UberOf(id);
    if (grab < 0 || ChosenUber(rider_, ubers_, grab) == variant) return false;
    UberChoices then = ubers_;
    then.second[static_cast<size_t>(grab)] = -1;
    if (ChosenUber(rider_, then, grab) != variant) then.second[static_cast<size_t>(grab)] = static_cast<i8>(variant);
    if ((clothes_.Text() + UbersText(then) + online::OtherBoardText(other_, {}) + LooksText(looks_)).size() > kLongestOutfit) return false;
    ubers_ = then;
    return true;
  }

  bool HasAny(i32 list, int depth) const {
    constexpr int kDeepest = 8;
    return depth < kDeepest && std::any_of(clothes_.Pieces().begin(), clothes_.Pieces().end(), [&](const Piece& p) {
      return p.list == list && (p.IsList() ? HasAny(p.id, depth + 1) : Listed(p));
    });
  }

  Clothes clothes_;
  int rider_;
  UberChoices ubers_;
  std::map<i32, std::string> lists_;
  std::map<std::string, i32> icons_;
  std::vector<Image> pictures_;
  online::MoreBoards more_;
  online::OtherBoard other_;  // over the one of theirs that is worn
  std::vector<online::ModOutfit> mods_;  // theirs
  std::vector<size_t> looks_;            // of those, what is on
  std::optional<Shown> shown_;
  bool onlyClothes_ = false;             // to paint one of them:
  i32 painted_ = -1;
};

online::Vec3 Three(const game::t4Vector& v) { return {v.x, v.y, v.z}; }

// The game's numbers for who is shown as what (cFERider::init).
unsigned int FilterOf(int who) {
  constexpr unsigned int kFilters[] = {0x1, 0x4, 0x20, 0x2, 0x8, 0x100, 0x200, 0x80, 0x10, 0x40};
  return who >= 0 && who < static_cast<int>(std::size(kFilters)) ? kFilters[who] : 0;
}

// The game's animations for them in its menus: standing to be dressed, and standing on the board to show an uber.
constexpr game::tAIAnimID kStands = static_cast<game::tAIAnimID>(0x1B2), kStandsOnBoard = static_cast<game::tAIAnimID>(0x1B4);

// cFERider, with cFEStateCharEquip's camera, or cFEStateUberTrick's while ubers are looked at.
class FrontEndRider final : public online::Standing {
public:
  FrontEndRider(const RiderMoves& rider, std::vector<u8> clips, std::vector<GondolaScene> scenes, float size, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures, std::shared_ptr<const online::Figure> finer, std::vector<i32> boardLists)
      : boardLists_(std::move(boardLists)), size_(size), moves_(std::move(clips), program, rider.Bones(), rider.Who()), pictures_(std::move(pictures)), finer_(std::move(finer)) {
    state_.light = light;
    state_.rim = game::cfm_sav::Render_Irradiance_kRimScale;  // cFERider::render
    const std::lock_guard lock(AnimationLock());
    moves_.Use();
    model_ = std::make_unique<game::cAnimModel>();
    const Skeleton& skeleton = moves_.Bones();
    model_->init(static_cast<int>(skeleton.parts.size()), 1);
    bones_.resize(skeleton.parts.size()), shapes_.resize(skeleton.parts.size());
    for (size_t i = 0; i < skeleton.parts.size(); ++i) {
      const SkeletonPart& part = skeleton.parts[i];
      bones_[i].resize(part.bones.size());
      for (size_t k = 0; k < part.bones.size(); ++k) std::memcpy(&bones_[i][k], part.bones[k].data(), sizeof(game::tMdfBone));
      shapes_[i].assign(part.shapes.begin(), part.shapes.end());
      model_->addModelPart(part.id, bones_[i].data(), static_cast<int>(bones_[i].size()), shapes_[i].data(), static_cast<int>(shapes_[i].size()));
    }
    model_->compile(false);
    root_ = model_->getBoneSkelIndex(1, "board_rootg"), child_ = model_->getBoneSkelIndex(1, "board_childg"), head_ = model_->getBoneSkelIndex(0, "head");
    anim_ = std::make_unique<game::cRiderAnim>();
    anim_->AnimModel = model_.get();
    anim_->FEFilter = FilterOf(moves_.Who().who);
    Resize(true);
    for (GondolaScene& s : scenes) AddScene(std::move(s), program);
    Resize(false);
    moves_.Use();
    anim_->reset();
    anim_->play(kStands, false, -1.0f);
    anim_->setupAnimation(false);
    if (!moves_.Who().effects.empty()) {
      for (const Build::Effect& e : moves_.Who().effects) worn_.Bolts.push_back({e.kind, {e.places[0], e.places[1]}});
      emitters_ = std::make_unique<game::cAttachedEmitterFX>(&worn_);
      boltOns_ = std::make_unique<game::cBoltOnFXInterface>(&worn_, emitters_.get());
      emitters_->setAnimModel(model_.get());
    }
    Show({});
  }
  ~FrontEndRider() override {
    const std::lock_guard lock(AnimationLock());
    moves_.Use();
    boltOns_.reset();
    emitters_.reset();
    anim_.reset();
    model_.reset();
  }

  void Follow(const online::Standing& before) override {
    const auto& b = static_cast<const FrontEndRider&>(before);  // the same character is the same game's
    riderAt_ = b.riderAt_, boardAt_ = b.boardAt_, board_ = b.board_, settled_ = b.settled_, boardTurn_ = b.boardTurn_, due_ = b.due_;
  }

  void Step(const Look& look, float seconds) override {
    const std::lock_guard lock(AnimationLock());
    constexpr float kStep = 1.0f / 60.0f;
    constexpr int kMostAtOnce = 10;
    const Scene* scene = look.waits ? SceneOf(look.way) : nullptr;
    (scene ? *scene->moves : moves_).Use();
    due_ = std::min(due_ + seconds, kStep * kMostAtOnce);
    const bool burns = emitters_ && due_ >= kStep;
    for (; due_ >= kStep; due_ -= kStep) {
      Perform(look);
      anim_->updateAnimation(1.0f, false);
      anim_->expireAnimation();
      Move(look);
      if (burns) {
        Show(look);
        model_->buildSkelMatrices();
        game::updateAttachedEmitters(emitters_.get());
        game::updateBoltOnFX(boltOns_.get());
      }
    }
    Show(look);
    if (burns) Burn();
  }
  const std::vector<Image>& Pictures() const override { return pictures_; }
  const State& Now() const override { return state_; }
  std::shared_ptr<const online::Figure> Finer() const override { return finer_; }
  std::span<const Way> Ways() const override { return ways_; }

private:
  // cFEStateCharEquip::update3DPositions: the rider close by, or their board while that is chosen, spinning.
  static online::Vec3 RiderAt(const Look& look) { return {-105.0f, look.closer * 320.0f - 100.0f, look.up * look.closer * 65.0f - 80.0f}; }
  static constexpr online::Vec3 kRiderAway{-250.0f, -650.0f, -215.0f}, kBoardAt{-100.0f, 45.0f, 15.0f};
  static inline const online::Vec3 kBoardAway{game::cfm_sav::FE_EquipScreen_kBoardFarPosition_X, game::cfm_sav::FE_EquipScreen_kBoardFarPosition_Y, -232.0f};

  // In the game a button shows an uber; here the one that is looked at is shown over and over.
  void Perform(const Look& look) {
    if (look.waits) {
      if (waits_ == look.way) return;
      if (!waits_) Resize(true);
      waits_ = look.way;
      // Each way from somewhere else in it: two of the same rider don't move as one.
      if (const Scene* scene = SceneOf(look.way)) {
        Play(*scene, 0.9f * static_cast<float>(look.way));
      } else {
        anim_->reset();
        anim_->play(kStands, false, -1.0f);  // as they do to be dressed
      }
      return;
    }
    constexpr int kFirstWait = 20, kWait = 45;  // steps
    if (const bool ubers = look.list >= kUbers && !online::MoreBoards::Has(look.list); ubers != ubers_) {
      ubers_ = ubers;
      anim_->reset();
      anim_->play(ubers ? kStandsOnBoard : kStands, false, -1.0f);
      shownUber_ = {};
    }
    if (!ubers_) return;
    const UberEntry now = UberOf(look.entry);
    if (now.grab != shownUber_.grab || now.variant != shownUber_.variant) shownUber_ = now, wait_ = kFirstWait;
    if (now.grab < 0) return;
    const auto uber = static_cast<game::tAIAnimID>(game::kGrabDB[now.grab].UberVars[now.variant].Anim);
    const game::tAIAnimID playing = anim_->getCurrentAnimID(game::kSEQR_Body);
    if (wait_ > 0 && --wait_ == 0) anim_->play(uber, true, -1.0f);
    else if (wait_ == 0 && playing != uber) {
      // It would go on through the air, for which the menus have no animation.
      anim_->play(kStandsOnBoard, true, 0.0f);
      wait_ = kWait;
    }
  }

  // The game only shows the board in the list of boards itself. Here it stays in the lists within that one, and also comes when the player looks at what it is burning with.
  bool ShowsBoard(const Look& look) const {
    constexpr i32 kFirstOnBoard = 22;  // cAttachedEmitterFX::findBones
    const auto& effects = moves_.Who().effects;
    return look.list == kBoards || online::MoreBoards::Has(look.list) || std::find(boardLists_.begin(), boardLists_.end(), look.list) != boardLists_.end() || std::any_of(effects.begin(), effects.end(), [&](const Build::Effect& e) {
      return e.piece == look.entry && std::max(e.places[0], e.places[1]) >= kFirstOnBoard;
    });
  }

  void Move(const Look& look) {
    const bool board = ShowsBoard(look);
    const online::Vec3 rider = board ? kRiderAway : RiderAt(look), shown = board ? kBoardAt : kBoardAway;
    if (board != board_) settled_ = false;
    board_ = board;
    if (settled_) {
      riderAt_ = rider, boardAt_ = shown;
    } else {
      const online::Vec3 riderStep = rider - riderAt_, boardStep = shown - boardAt_, step = board ? boardStep : riderStep;
      riderAt_ = riderAt_ + riderStep * 0.2f, boardAt_ = boardAt_ + boardStep * 0.2f;
      settled_ = Dot(step, step) < 0.2f;
    }
    if (++boardTurn_ >= 360.0f) boardTurn_ -= 360.0f;
  }

  void Show(const Look& look) {
    using game::t4Vector;
    game::tPose poses[2] = {game::tPose::Identity, game::tPose::Identity};
    if (look.waits) {
      if (const Scene* scene = SceneOf(look.way)) {
        // cRider::OnStartObjectUse. Every scene fits the other end of the cabin as well, turned around.
        const bool other = look.way % 2 != 0;
        online::Vec3 at = scene->at * 100.0f;
        const float time = anim_->getCurrentAnimSequence(game::kSEQR_Body)->getTime(0);
        const auto next = std::find_if(scene->outside.begin(), scene->outside.end(), [&](const GondolaScene::Move& m) { return m.from > time; });
        if (next != scene->outside.begin()) at = at + std::prev(next)->by * 100.0f;
        if (other) at.x = -at.x, at.y = -at.y;
        static_cast<game::tquat&>(poses[0].Q).rotate(t4Vector::ZAxis, game::deg2rad(scene->turn - 90.0f + (other ? 180.0f : 0.0f)));
        poses[0].P = t4Vector(at.x, at.y, at.z, 1.0f);
        poses[1] = poses[0];  // the scene says what they do with the board
      } else {
        static_cast<game::tquat&>(poses[0].Q).rotate(t4Vector::ZAxis, look.turn + game::deg2rad(-10.0f));
        poses[1].P = t4Vector(0.0f, 10000.0f, 0.0f, 1.0f);  // as the game puts it away
      }
      model_->transform(poses);
      if (const Scene* scene = SceneOf(look.way); scene && !scene->board) {
        poses[1].P = t4Vector(0.0f, 10000.0f, 0.0f, 1.0f);
        model_->transform(poses);
      }
      Out({100.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f});
      return;
    }
    if (ubers_) {
      // As far across the picture when they are closer. Nearer and lower than in the game, which has lists under them.
      constexpr float kEyeAway = 660.0f, kAcross = -190.0f, kAlong = 30.0f, kCloser = 200.0f, kHeight = -10.0f;
      const float along = kAlong + look.closer * kCloser;
      poses[0].P = t4Vector(kAcross * (kEyeAway - along) / (kEyeAway - kAlong), along, kHeight + look.up * look.closer * 40.0f, 1.0f);
      static_cast<game::tquat&>(poses[0].Q).rotate(t4Vector::ZAxis, look.turn + game::deg2rad(62.0f));
      poses[1] = poses[0];
      model_->transform(poses);
      Out({0.0f, kEyeAway, 80.0f}, {0.0f, 0.0f, 80.0f});
      return;
    }
    poses[0].P = t4Vector(riderAt_.x, riderAt_.y, riderAt_.z, 1.0f);
    static_cast<game::tquat&>(poses[0].Q).rotate(t4Vector::ZAxis, look.turn + game::deg2rad(80.0f));
    poses[1].P = t4Vector(boardAt_.x, boardAt_.y, boardAt_.z, 1.0f);
    auto& board = static_cast<game::tquat&>(poses[1].Q);
    board.rotate(t4Vector::ZAxis, game::deg2rad(245.0f));
    board.rotate(t4Vector::YAxis, game::deg2rad(320.0f));
    board.rotate(t4Vector::XAxis, game::deg2rad(boardTurn_ + 90.0f));
    // The board is by itself, whatever the animation has it do (cFERider::updateModelPose).
    for (const int bone : {root_, child_}) {
      if (bone < 0) continue;
      model_->BoneOffset[bone] = t4Vector::Origin;
      static_cast<game::tquat*>(model_->BoneQuaternion)[bone] = game::tquat::Identity;
    }
    model_->transform(poses);
    Out({-110.0f, 394.0f, 0.0f}, {-35.0f, 0.0f, 0.0f});
  }

  // What comes of what they wear (cAttachedEmitterFX::render).
  void Burn() {
    worn_.Effects.Puffs.clear();
    emitters_->render();
    auto spray = std::make_shared<online::RiderSpray>();
    for (const auto& p : worn_.Effects.Puffs) {
      spray->puffs.push_back({.picture = p.Texture, .place = Three(p.P) * 0.01f, .radius = p.Size * 0.01f, .colour = {p.Colour[0], p.Colour[1], p.Colour[2], p.Colour[3]},
                              .blend = p.Adds ? online::SpriteBlend::Add : online::SpriteBlend::Alpha});
    }
    state_.spray = std::move(spray);
  }

  void Out(online::Vec3 eye, online::Vec3 to) {
    state_.bones.resize(static_cast<size_t>(model_->TotalBones));
    for (size_t i = 0; i < state_.bones.size(); ++i) {
      game::t4Matrix m;
      model_->SkelPoses[i].matrix(m);
      state_.bones[i] = {Three(m.getXAxis()) * drawn_, Three(m.getYAxis()) * drawn_, Three(m.getZAxis()) * drawn_, Three(model_->SkelPoses[i].P) * 0.01f};
    }
    if (head_ >= 0 && static_cast<size_t>(head_) < state_.bones.size()) state_.head = state_.bones[static_cast<size_t>(head_)].offset;
    size_t shapes = 0;
    for (int i = 0; i < model_->NumModelParts; ++i) shapes += static_cast<size_t>(model_->ModelRefs[i].NumMorphTargs);
    state_.shapes.assign(model_->MorphChannels, model_->MorphChannels + shapes);

    const online::Vec3 way = online::Normalised(to - eye);
    // The game's angle is half of what a 4:3 picture shows across; ours is the whole of what any shows up and down.
    state_.camera = {.position = eye * 0.01f, .yaw = std::atan2(way.y, way.x), .pitch = 0.0f, .fieldOfView = 2.0f * std::atan(std::tan(game::deg2rad(25.0f)) * 0.75f)};
  }

  // The equipment screen shows everybody equally large; in the game's scenes, as in a race, they are as large as they are
  // (cRider::initModel).
  void Resize(bool own) {
    drawn_ = own ? size_ : 1.0f;
    model_->setScale(drawn_, drawn_);  // that is only how far apart their bones are: Out has what is on them as large
  }

  struct Scene {
    std::shared_ptr<const RiderMoves> moves;  // its own animations
    int clip = 0;
    online::Vec3 at;
    float turn = 0.0f;
    std::vector<GondolaScene::Move> outside;
    bool board = false;
  };
  // Two ways for each scene: as it is, and at the other end of the cabin.
  const Scene* SceneOf(i32 way) const { return way >= 0 && static_cast<size_t>(way) < scenes_.size() * 2 ? &scenes_[static_cast<size_t>(way) / 2] : nullptr; }

  // cRider::DoInSeqAnimUpdate. The scene's moves are in use.
  void Play(const Scene& scene, float from) {
    anim_->reset();
    anim_->playFromAnimID(game::kAID_ScripterBody, game::tAnimID(0, scene.clip), 0.0f);
    game::cAnimSequence* sequence = anim_->getCurrentAnimSequence(game::kSEQR_Body);
    if (const float length = sequence->getTotalTime(0); length > 0.0f) sequence->setSubAnimTime(0, std::fmod(from, length));
    anim_->setupAnimation(false);
  }

  void AddScene(GondolaScene s, std::span<const u8> program) {
    Scene& scene = scenes_.emplace_back(Scene{.clip = s.clip, .at = s.at, .turn = s.turn, .outside = std::move(s.outside), .board = s.board});
    scene.moves = std::make_shared<RiderMoves>(std::move(s.clips), program, moves_.Bones(), moves_.Who());
    if (static_cast<size_t>(s.clip) >= scene.moves->InFile()) {
      scenes_.pop_back();  // damaged
      return;
    }
    // How much room it takes: a look at them every now and then.
    constexpr float kEvery = 0.4f, kLongest = 15.0f, kAround = 0.1f, kFar = 1000.0f;
    scene.moves->Use();
    Play(scene, 0.0f);
    const float lasts = anim_->getCurrentAnimSequence(game::kSEQR_Body)->getTotalTime(0);
    const float length = std::min(lasts, kLongest);
    Way way{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}, !scene.outside.empty()};
    // Some scenes go through the cabin's walls, where the game's camera doesn't see it. Ours looks at all of it, so they are
    // moved in: its long walls, its ends and the slanting corners between them, up to the windows, which are further out.
    // Whoever sits on the floor would sit in the bench behind them: those stay in front of the benches.
    struct Wall {
      online::Vec3 out;
      float away, bench;
    };
    constexpr Wall kWalls[] = {{{1.0f, 0.0f}, 1.22f, 0.95f}, {{-1.0f, 0.0f}, 1.22f, 0.95f}, {{0.0f, 1.0f}, 2.4f, 2.08f}, {{0.0f, -1.0f}, 2.44f, 2.12f}, {{0.632f, 0.775f}, 2.21f, 1.9f}, {{0.632f, -0.775f}, 2.28f, 1.92f}, {{-0.632f, 0.775f}, 2.24f, 1.9f}, {{-0.632f, -0.775f}, 2.24f, 1.92f}};
    constexpr float kHeadRoom = 0.2f, kSill = 0.8f, kWindows = 0.12f;
    constexpr float kOnFloor = 0.3f, kBack = 0.22f;  // how high their hips are at most, and how thick they are behind their bones
    constexpr size_t kHips = 1;
    std::array<float, std::size(kWalls)> through, intoBench;
    through.fill(-kFar), intoBench.fill(-kFar);
    bool sits = true;
    for (float time = 0.0f; time < std::max(length, kEvery); time += kEvery) {
      Play(scene, time);
      Look look;
      look.waits = true, look.way = static_cast<i32>(scenes_.size() * 2 - 2);
      Show(look);
      for (size_t i = 0; i < state_.bones.size(); ++i) {
        if (!scene.board && (static_cast<int>(i) == root_ || static_cast<int>(i) == child_)) continue;
        const online::Vec3 at = state_.bones[i].offset;
        way.low = {std::min(way.low.x, at.x - kAround), std::min(way.low.y, at.y - kAround), std::min(way.low.z, at.z)};
        way.high = {std::max(way.high.x, at.x + kAround), std::max(way.high.y, at.y + kAround), std::max(way.high.z, at.z)};
        if (i == kHips) sits &= at.z < kOnFloor;
        for (size_t w = 0; w < through.size(); ++w) intoBench[w] = std::max(intoBench[w], Dot(at, kWalls[w].out) - kWalls[w].bench + kBack);
        for (size_t w = 0; w < through.size(); ++w) through[w] = std::max(through[w], Dot(at, kWalls[w].out) - kWalls[w].away - (at.z > kSill ? kWindows : 0.0f) + (static_cast<int>(i) == head_ ? kHeadRoom : 0.0f));
      }
    }
    online::Vec3 in;
    if (sits) through = intoBench;
    for (size_t w = 0; w < through.size() && !way.outside; ++w) in = in - kWalls[w].out * std::max(through[w] + Dot(in, kWalls[w].out), 0.0f);
    in.y += way.low.y + way.high.y < 0.0f ? -kLongerGondola : kLongerGondola;  // along with the end of the cabin they are at
    scene.at = scene.at + in, way.low = way.low + in, way.high = way.high + in;
    ways_.push_back(way);
    ways_.push_back({{-way.high.x, -way.high.y, way.low.z}, {-way.low.x, -way.low.y, way.high.z}, way.outside});
  }

  float size_ = 1.0f;  // while they wait
  float drawn_ = 1.0f;  // now (Resize)
  std::vector<Scene> scenes_;  // for when they wait with others
  std::vector<Way> ways_;
  RiderMoves moves_;
  std::vector<std::vector<game::tMdfBone>> bones_;
  std::vector<std::vector<int>> shapes_;
  std::unique_ptr<game::cAnimModel> model_;
  std::unique_ptr<game::cRiderAnim> anim_;
  std::vector<Image> pictures_;
  std::shared_ptr<const online::Figure> finer_;
  game::cFERider worn_;
  std::unique_ptr<game::cAttachedEmitterFX> emitters_;  // null for who wears nothing that burns, smokes or sparks
  std::unique_ptr<game::cBoltOnFXInterface> boltOns_;
  int root_ = -1, child_ = -1, head_ = -1;
  std::vector<i32> boardLists_;
  online::Vec3 riderAt_ = RiderAt({}), boardAt_ = kBoardAway;
  bool board_ = false, settled_ = true;
  bool ubers_ = false;
  std::optional<i32> waits_;  // the way
  UberEntry shownUber_;
  int wait_ = 0;
  float boardTurn_ = 0.0f;
  float due_ = 0.0f;
  State state_;
};

}  // namespace

std::unique_ptr<online::Wardrobe> MakeWardrobe(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames,
                                               online::OtherBoard board, online::MoreBoards more, std::vector<online::ModOutfit> mods, const std::vector<std::string>& looks) {
  return std::make_unique<Equipment>(std::move(clothes), rider, ubers, filesDir, std::move(pictures), pictureNames, board, std::move(more), std::move(mods), looks, false, -1);
}

std::unique_ptr<online::Wardrobe> MakeClothesList(Clothes clothes, i32 painted, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames) {
  return std::make_unique<Equipment>(std::move(clothes), 0, UberChoices{}, filesDir, std::move(pictures), pictureNames, online::OtherBoard{}, online::MoreBoards({}, {}, {}, {}, {}, {}), std::vector<online::ModOutfit>{}, std::vector<std::string>{}, true, painted);
}

std::unique_ptr<online::Standing> MakeStanding(const RiderMoves& rider, std::vector<u8> clips, std::vector<GondolaScene> scenes, float size, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures, std::shared_ptr<const online::Figure> finer, std::vector<i32> boardLists) {
  return std::make_unique<FrontEndRider>(rider, std::move(clips), std::move(scenes), size, program, light, std::move(pictures), std::move(finer), std::move(boardLists));
}

}  // namespace ssx::online::ssx3
