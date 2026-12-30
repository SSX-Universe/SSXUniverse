#include "character_maker.h"

#include "piece_icon.h"
#include "ssx/core/log.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

namespace ssx::app {
namespace {

constexpr const char* kPieces[] = {"Body", "Head", "Top", "Hands", "Legs", "Feet"};
constexpr const char* kMeasures[] = {"Height", "Width", "Shoulders", "Head", "Arms", "Legs"};
static_assert(std::size(kPieces) == online::kRegions + 1 && std::size(kMeasures) == std::size(online::kBuildLimits));

// Their head and shoulders, as the lists show riders.
online::Figure Bust(const online::Character& who, const online::Standing::State& state) {
  float low = state.head.z;
  for (size_t b = 0; b < who.anatomy.bones.size() && b < state.bones.size(); ++b) {
    if (who.anatomy.bones[b].part == online::BodyPart::Chest) low = std::min(low, state.bones[b].offset.z);
  }
  online::Figure out = who.figure;
  std::vector<online::CourseVertex> posed(out.vertices.size());
  online::PoseFigure(out, state.bones, state.shapes, state.light, state.rim, state.camera.position, posed.data());
  out.indices.clear(), out.parts.clear();
  for (online::FigurePart part : who.figure.parts) {
    if (part.underfoot) continue;
    const u32 first = static_cast<u32>(out.indices.size());
    for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
      const u32* corner = &who.figure.indices[part.firstIndex + i];
      if (std::all_of(corner, corner + 3, [&](u32 v) { return posed[v].position.z >= low; })) out.indices.insert(out.indices.end(), corner, corner + 3);
    }
    part.firstIndex = first, part.indexCount = static_cast<u32>(out.indices.size()) - first;
    if (part.indexCount > 0) out.parts.push_back(part);
  }
  return out;
}

}  // namespace

CharacterMaker::CharacterMaker(rhi::Device& device, Setup setup) : setup_(std::move(setup)), name_(setup_.name), recipe_(setup_.recipe), figure_(device) {
  canDraw_ = figure_.Init();
  if (!canDraw_) error_ = "This computer can't draw them.";
  List();
  Load();
}

CharacterMaker::~CharacterMaker() {
  if (loader_.joinable()) loader_.join();
}

void CharacterMaker::List() {
  pieces_.clear(), measures_.clear();
  pieces_.push_back({kPieces[0], recipe_.base.id});
  for (size_t r = 0; r < online::kRegions; ++r) pieces_.push_back({kPieces[r + 1], recipe_.regions[r].id});
  for (size_t m = 0; m < std::size(kMeasures); ++m) measures_.push_back({kMeasures[m], recipe_.build.*online::kBuildLimits[m].value, online::kBuildLimits[m].least, online::kBuildLimits[m].most});
}

void CharacterMaker::SetPiece(int piece, const std::string& riderId) {
  if (piece < 0 || static_cast<size_t>(piece) >= pieces_.size() || (piece == 0 && riderId.empty())) return;
  online::Recipe::From& from = piece > 0 ? recipe_.regions[static_cast<size_t>(piece - 1)] : recipe_.base;
  from = riderId.empty() ? online::Recipe::From{} : online::Recipe::From{riderId, setup_.outfitOf(riderId)};
  List();
}

online::Wardrobe::Shown CharacterMaker::ShownOf(int piece) const {
  online::Wardrobe::Shown out{.board = piece == 0};
  for (size_t r = 0; r < online::kRegions; ++r) out.regions[r] = piece == 0 ? recipe_.regions[r].id.empty() : r == static_cast<size_t>(piece - 1);
  return out;
}

void CharacterMaker::Wear(int piece, const std::string& outfit) {
  if (piece < 0 || static_cast<size_t>(piece) >= pieces_.size() || Dressed(piece).outfit == outfit) return;
  const online::Recipe::From from{Dressed(piece).id, outfit};
  (piece > 0 ? recipe_.regions[static_cast<size_t>(piece - 1)] : recipe_.base) = from;
  List();
}

void CharacterMaker::Refresh(std::unique_ptr<online::Content> content) {
  if (loader_.joinable()) loader_.join(), TakeLoaded();
  setup_.content = std::move(content);
  shown_ = {};
}

void CharacterMaker::SetMeasure(int measure, int percent) {
  if (measure < 0 || static_cast<size_t>(measure) >= std::size(online::kBuildLimits)) return;
  const online::BuildLimit& limit = online::kBuildLimits[measure];
  recipe_.build.*limit.value = std::clamp(percent, limit.least, limit.most);
  List();
}

void CharacterMaker::Load() {
  loaded_ = false;
  next_ = {};
  next_.recipe = shown_ = recipe_;
  next_.turns = !standing_ || recipe_.base.id != stands_;
  loader_ = std::thread([this] {
    Loaded& n = next_;
    if (const std::string text = online::WriteRecipe(n.recipe); text.empty()) n.error = "That is more than can be kept of them. Choose simpler outfits.";
    else if (setup_.content->LoadCharacter(std::string(online::kMadeGame) + "/rider/0", text, n.character, &n.error)) n.standing = online::StandUp(*setup_.content, n.character, &n.error);
    if (n.standing && n.turns) n.turn = TurnToFace(*n.standing, n.character);
    // Their board is part of the body's outfit, but who stands here isn't riding.
    std::erase_if(n.character.figure.parts, [](const online::FigurePart& part) { return part.underfoot; });
    online::Repaint(n.character.figure, online::kMadeWhite, setup_.whiteOf(n.recipe.base.id));  // for the light they stand in
    loaded_ = true;
  });
}

void CharacterMaker::TakeLoaded() {
  Loaded n = std::exchange(next_, {});
  error_ = n.standing ? std::string() : "They can't be shown: " + n.error;
  if (!n.standing) return log::Warn("A character can't be shown in the creator: {}", n.error);
  if (standing_) n.standing->Follow(*standing_);
  if (n.turns) controls_.look.turn = n.turn;
  stands_ = n.recipe.base.id;
  standing_ = std::move(n.standing), character_ = std::move(n.character);
  if (!canDraw_ || !figure_.SetFigure(character_.figure, standing_->Pictures())) error_ = "This computer can't draw them.";
}

void CharacterMaker::Update(float dt) {
  if (loader_.joinable() && loaded_) loader_.join(), TakeLoaded();
  if (!loader_.joinable() && !(shown_ == recipe_)) Load();
  controls_.Update(dt);
  if (standing_) standing_->Step(controls_.look, dt);
}

std::string CharacterMaker::Finish(Image& picture) {
  while (loader_.joinable() || !(shown_ == recipe_)) {
    if (!loader_.joinable()) Load();
    loader_.join(), TakeLoaded();
  }
  if (!error_.empty() || !standing_) return {};
  // As they stand on their own, not as the player has turned them.
  std::string error;
  if (const std::unique_ptr<online::Standing> still = setup_.content->Stand(character_, &error)) {
    online::Standing::Look look;
    look.turn = TurnToFace(*still, character_);
    still->Step(look, 0.0f);
    const online::Standing::State state = SeenAhead(still->Now());
    picture = DrawIcon(Bust(character_, state), state);
  }
  return online::WriteRecipe(recipe_);
}

const render::CanvasImage* CharacterMaker::Picture(Vec2 screen, const Rect& area) {
  controls_.stage = area;
  if (!canDraw_ || !standing_ || !figure_.HasFigure()) return nullptr;
  figure_.Resize(screen, area);
  asked_ = true;
  picture_ = {figure_.Width(), figure_.Height(), {{figure_.Colour(), figure_.Width(), figure_.Height()}}};
  return &picture_;
}

std::string CharacterMaker::Doing() const { return !error_.empty() ? error_ : loader_.joinable() ? "Changing\xE2\x80\xA6" : ""; }

void CharacterMaker::Draw(rhi::CommandList& cl) {
  if (std::exchange(asked_, false) && standing_) figure_.Draw(cl, standing_->Now());
}

}  // namespace ssx::app
