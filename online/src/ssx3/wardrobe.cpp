#include "wardrobe.h"

#include "ubers.h"
#include "words.h"

#include "common.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "be/beintbagt.h"
#include "bx/math3d.h"
#include "confman/cmfe.h"
#include "eamath.h"
#include "visualfx/attachedemitterfx.h"
#include "visualfx/boltonfxinterface.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace ssx::online::ssx3 {
namespace game {
void updateAttachedEmitters(void* fx);  // as ai/rider.h has them
void updateBoltOnFX(void* fx);
}  // namespace game
namespace {

constexpr i32 kBoards = 3;           // the list in which the board comes into the picture (gEquipCameraFolder)

// After all the table's numbers: the list of grabs, then each grab's list, then the ubers in those, a hundred apart.
constexpr i32 kUbers = 1 << 16, kGrabs = kUbers + 1, kInGrabs = kUbers + 1000, kApart = 100;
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
  Equipment(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& names)
      : clothes_(std::move(clothes)), rider_(rider), ubers_(ubers), pictures_(std::move(pictures)) {
    const Words words(filesDir);
    for (const Piece& p : clothes_.Pieces()) {
      if (!p.IsList() || lists_.contains(p.id)) continue;
      const std::string name = words.Find(p.name);
      lists_[p.id] = name.empty() ? p.name.substr(p.name.rfind('_') + 1) : name;
    }
    for (size_t i = 0; i < names.size(); ++i) icons_.emplace(names[i], static_cast<i32>(i));
  }

  // cFEStateCharEquip::buildItemList
  std::vector<Entry> List(i32 id) const override {
    if (id >= kUbers) return ListUbers(id);
    std::vector<const Piece*> found;
    for (const Piece& p : clothes_.Pieces()) {
      if (p.list == id && !p.name.empty() && (p.IsList() ? HasAny(p.id, 0) : p.CanBeChosen())) found.push_back(&p);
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
      e.name = p->name;
      e.worn = p->worn;
      Clothes then = clothes_;  // cFEStateCharEquip::drawEquipRow tries it on as well
      e.allowed = then.Wear(p->id, !p->worn);
      if (const auto icon = icons_.find(p->icon); icon != icons_.end()) e.picture = icon->second;
    }
    if (id == kTop) entries.push_back({.id = kUbers, .name = "Ubers", .opens = true});
    return entries;
  }

  bool Press(i32 id) override {
    if (id >= kUbers) return ChooseUber(id);
    const Piece* p = clothes_.Find(id);
    if (!p || !p->CanBeChosen()) return false;
    Clothes then = clothes_;
    if (!then.Wear(id, !p->worn) || then.Text().size() + UbersText(ubers_).size() > kLongestOutfit) return false;
    clothes_ = std::move(then);
    return true;
  }

  const std::vector<Image>& Pictures() const override { return pictures_; }
  std::string Outfit() const override { return clothes_.Text() + UbersText(ubers_); }

private:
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
    if (clothes_.Text().size() + UbersText(then).size() > kLongestOutfit) return false;
    ubers_ = then;
    return true;
  }

  bool HasAny(i32 list, int depth) const {
    constexpr int kDeepest = 8;
    return depth < kDeepest && std::any_of(clothes_.Pieces().begin(), clothes_.Pieces().end(), [&](const Piece& p) {
      return p.list == list && (p.IsList() ? HasAny(p.id, depth + 1) : p.CanBeChosen());
    });
  }

  Clothes clothes_;
  int rider_;
  UberChoices ubers_;
  std::map<i32, std::string> lists_;
  std::map<std::string, i32> icons_;
  std::vector<Image> pictures_;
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
  FrontEndRider(const RiderMoves& rider, std::vector<u8> clips, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures)
      : moves_(std::move(clips), program, rider.Bones(), rider.Who()), pictures_(std::move(pictures)) {
    state_.light = light;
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
    root_ = model_->getBoneSkelIndex(1, "board_rootg"), child_ = model_->getBoneSkelIndex(1, "board_childg");
    anim_ = std::make_unique<game::cRiderAnim>();
    anim_->AnimModel = model_.get();
    anim_->FEFilter = FilterOf(moves_.Who().who);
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
    moves_.Use();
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

private:
  // cFEStateCharEquip::update3DPositions: the rider close by, or their board while that is chosen, spinning.
  static online::Vec3 RiderAt(const Look& look) { return {-105.0f, look.closer * 320.0f - 100.0f, look.up * look.closer * 65.0f - 80.0f}; }
  static constexpr online::Vec3 kRiderAway{-250.0f, -650.0f, -215.0f}, kBoardAt{-100.0f, 45.0f, 15.0f};
  // Four times as far aside as in the game, to be out of sight on a wide screen too.
  static constexpr online::Vec3 kBoardAway{4.0f * game::cfm_sav::FE_EquipScreen_kBoardFarPosition_X, game::cfm_sav::FE_EquipScreen_kBoardFarPosition_Y, -232.0f};

  // In the game a button shows an uber; here the one that is looked at is shown over and over.
  void Perform(const Look& look) {
    constexpr int kFirstWait = 20, kWait = 45;  // steps
    if (const bool ubers = look.list >= kUbers; ubers != ubers_) {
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

  // The game only shows the board among the boards. Here it also comes when the player looks at what it is burning with.
  bool ShowsBoard(const Look& look) const {
    constexpr i32 kFirstOnBoard = 22;  // cAttachedEmitterFX::findBones
    const auto& effects = moves_.Who().effects;
    return look.list == kBoards || std::any_of(effects.begin(), effects.end(), [&](const Build::Effect& e) {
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
      state_.bones[i] = {Three(m.getXAxis()), Three(m.getYAxis()), Three(m.getZAxis()), Three(model_->SkelPoses[i].P) * 0.01f};
    }
    size_t shapes = 0;
    for (int i = 0; i < model_->NumModelParts; ++i) shapes += static_cast<size_t>(model_->ModelRefs[i].NumMorphTargs);
    state_.shapes.assign(model_->MorphChannels, model_->MorphChannels + shapes);

    const online::Vec3 way = online::Normalised(to - eye);
    // The game's angle is half of what a 4:3 picture shows across; ours is the whole of what any shows up and down.
    state_.camera = {.position = eye * 0.01f, .yaw = std::atan2(way.y, way.x), .pitch = 0.0f, .fieldOfView = 2.0f * std::atan(std::tan(game::deg2rad(25.0f)) * 0.75f)};
  }

  RiderMoves moves_;
  std::vector<std::vector<game::tMdfBone>> bones_;
  std::vector<std::vector<int>> shapes_;
  std::unique_ptr<game::cAnimModel> model_;
  std::unique_ptr<game::cRiderAnim> anim_;
  std::vector<Image> pictures_;
  game::cFERider worn_;
  std::unique_ptr<game::cAttachedEmitterFX> emitters_;  // null for who wears nothing that burns, smokes or sparks
  std::unique_ptr<game::cBoltOnFXInterface> boltOns_;
  int root_ = -1, child_ = -1;
  online::Vec3 riderAt_ = RiderAt({}), boardAt_ = kBoardAway;
  bool board_ = false, settled_ = true;
  bool ubers_ = false;
  UberEntry shownUber_;
  int wait_ = 0;
  float boardTurn_ = 0.0f;
  float due_ = 0.0f;
  State state_;
};

}  // namespace

std::unique_ptr<online::Wardrobe> MakeWardrobe(Clothes clothes, int rider, const UberChoices& ubers, const std::string& filesDir, std::vector<Image> pictures, const std::vector<std::string>& pictureNames) {
  return std::make_unique<Equipment>(std::move(clothes), rider, ubers, filesDir, std::move(pictures), pictureNames);
}

std::unique_ptr<online::Standing> MakeStanding(const RiderMoves& rider, std::vector<u8> clips, std::span<const u8> program, const online::LightAround& light, std::vector<Image> pictures) {
  return std::make_unique<FrontEndRider>(rider, std::move(clips), program, light, std::move(pictures));
}

}  // namespace ssx::online::ssx3
