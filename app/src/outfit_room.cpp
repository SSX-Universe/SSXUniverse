#include "outfit_room.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {
namespace {

constexpr float kTurn = 3.14f;    // radians a second
constexpr float kCloser = 2.5f;   // of the whole way, a second
constexpr float kDeadZone = 0.2f;

}  // namespace

OutfitsAhead::~OutfitsAhead() {
  if (thread_.joinable()) thread_.join();
}

void OutfitsAhead::Finish() {
  if (!thread_.joinable() || !done_) return;
  thread_.join();
  if (reading_.standing) ready_ = std::move(reading_);
  reading_ = {};
}

void OutfitsAhead::Update(const std::string& characterId, const std::string& outfit, bool ownScreen, const std::function<std::unique_ptr<online::Content>(const std::string& gameId)>& contentOf, float dt) {
  constexpr float kStays = 0.7f;  // seconds
  if (Which now{characterId, outfit, ownScreen}; now != want_) want_ = std::move(now), waited_ = 0.0f;
  waited_ += dt;
  Finish();
  if (thread_.joinable() || waited_ < kStays || want_ == have_) return;
  ready_.reset();
  have_ = want_;
  if (characterId.empty()) return;
  reading_.content = contentOf(std::string(online::ContentGame(characterId)));
  if (!reading_.content) return;
  reading_.characterId = characterId;
  done_ = false;
  thread_ = std::thread([this, outfit, ownScreen] {
    // What goes wrong is told when it is opened, which then reads it again.
    OutfitParts& r = reading_;
    r.wardrobe = r.content->OpenWardrobe(r.characterId, outfit, nullptr);
    if (r.wardrobe) r.standing = online::LoadStanding(*r.content, r.characterId, r.wardrobe->Outfit(), r.character, nullptr);
    if (r.standing && ownScreen && r.content->HasDressingRoom()) r.room = r.content->LoadDressingRoom(r.characterId, nullptr);
    done_ = true;
  });
}

std::optional<OutfitParts> OutfitsAhead::Take(const std::string& characterId, const std::string& outfit) {
  Finish();
  if (!ready_ || have_.characterId != characterId || have_.outfit != outfit) return std::nullopt;
  std::optional<OutfitParts> taken = std::move(ready_);
  Clear();
  return taken;
}

OutfitRoom::OutfitRoom(rhi::Device& device, OutfitParts parts)
    : device_(device), content_(std::move(parts.content)), wardrobe_(std::move(parts.wardrobe)), characterId_(std::move(parts.characterId)), name_(std::move(parts.name)), figure_(device) {
  for (const Image& image : wardrobe_->Pictures()) pictures_.push_back(render::MakeCanvasImage(device_, image));
  worn_ = wardrobe_->Outfit();
  canDraw_ = figure_.Init();
  if (!canDraw_) log::Error("The outfits' characters can't be drawn");
  failed_ = !canDraw_;
  canStage_ = content_->HasDressingRoom();
  // What is there already is taken as if it had just been read.
  if (parts.standing) {
    loading_ = worn_;
    nextCharacter_ = std::move(parts.character), nextStanding_ = std::move(parts.standing);
    TakeOutfit();
  }
  if (parts.room && canStage_ && standing_) nextRoom_ = std::move(parts.room), TakeRoom();
}

OutfitRoom::~OutfitRoom() {
  for (Loader* loader : {&outfitLoader_, &roomLoader_}) {
    if (loader->thread.joinable()) loader->thread.join();
  }
  for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
}

void OutfitRoom::LoadOutfit() {
  loading_ = worn_;
  outfitLoader_.done = false;
  outfitLoader_.thread = std::thread([this] {
    outfitLoader_.error.clear();
    nextStanding_ = online::LoadStanding(*content_, characterId_, loading_, nextCharacter_, &outfitLoader_.error);
    outfitLoader_.done = true;
  });
}

void OutfitRoom::LoadRoom() {
  roomLoader_.done = false;
  roomLoader_.thread = std::thread([this] {
    nextRoom_ = content_->LoadDressingRoom(characterId_, &roomLoader_.error);
    roomLoader_.done = true;
  });
}

void OutfitRoom::OnEvent(const platform::Event& e) {
  using platform::EventType;
  using platform::GamepadAxis;
  using platform::GamepadButton;
  switch (e.type) {
    case EventType::KeyDown:
    case EventType::KeyUp:
      if (e.key < platform::Key::Count) keys_[static_cast<size_t>(e.key)] = e.type == EventType::KeyDown;
      break;
    case EventType::GamepadDisconnected: pads_.erase(e.gamepadId); break;
    case EventType::GamepadAxisMotion: {
      const float value = std::abs(e.axisValue) < kDeadZone ? 0.0f : e.axisValue;
      if (e.gamepadAxis == GamepadAxis::RightX) pads_[e.gamepadId].x = value;
      if (e.gamepadAxis == GamepadAxis::RightY) pads_[e.gamepadId].y = value;
      break;
    }
    case EventType::GamepadButtonDown:
    case EventType::GamepadButtonUp:
      if (e.gamepadButton == GamepadButton::RightShoulder) pads_[e.gamepadId].closer = e.type == EventType::GamepadButtonDown;
      if (e.gamepadButton == GamepadButton::LeftShoulder) pads_[e.gamepadId].away = e.type == EventType::GamepadButtonDown;
      break;
    case EventType::MouseMove:
      if (dragging_ && stage_.w > 0.0f) look_.turn += (e.x - mouse_.x) / stage_.w * 6.28f;
      mouse_ = {e.x, e.y};
      break;
    case EventType::MouseButtonDown:
    case EventType::MouseButtonUp:
      if (e.mouseButton == platform::MouseButton::Left) dragging_ = e.type == EventType::MouseButtonDown && mouse_.x > stage_.x;
      break;
    case EventType::MouseWheel:
      if (mouse_.x > stage_.x) look_.closer = std::clamp(look_.closer + e.y * 0.15f, 0.0f, 1.0f);
      break;
    default: break;
  }
}

void OutfitRoom::TakeOutfit() {
  shown_ = loading_;
  failed_ = !nextStanding_ || !figure_.SetFigure(nextCharacter_.figure, nextStanding_->Pictures());
  if (failed_) {
    log::Warn("{} can't be shown in this outfit: {}", name_, outfitLoader_.error);
  } else {
    if (standing_) nextStanding_->Follow(*standing_);
    standing_ = std::move(nextStanding_);
    character_ = std::move(nextCharacter_);
    if (dressed_ && !dressed_->SetDressed(character_.figure)) dressed_.reset(), canStage_ = false;
  }
  nextStanding_.reset();
  nextCharacter_ = {};
}

void OutfitRoom::TakeRoom() {
  auto stage = std::make_unique<DressingStage>(device_);
  if (nextRoom_ && stage->Init(std::move(nextRoom_), name_) && stage->SetDressed(character_.figure)) {
    dressed_ = std::move(stage);
  } else {
    log::Warn("{}'s own game's outfit screen can't be shown: {}", name_, roomLoader_.error.empty() ? "it can't be drawn" : roomLoader_.error);
    canStage_ = false;
  }
  nextRoom_.reset();
}

void OutfitRoom::Update(float dt) {
  if (outfitLoader_.Finished()) outfitLoader_.thread.join(), TakeOutfit();
  if (standing_ && roomLoader_.Finished()) roomLoader_.thread.join(), TakeRoom();  // it opens with them in it
  if (canDraw_ && !outfitLoader_.thread.joinable() && (worn_ != shown_ || (!standing_ && !failed_))) LoadOutfit();
  if (canDraw_ && canStage_ && ownWanted_ && !dressed_ && !roomLoader_.thread.joinable()) LoadRoom();

  const auto down = [&](platform::Key k) { return keys_[static_cast<size_t>(k)] ? 1.0f : 0.0f; };
  using platform::Key;
  float turn = down(Key::D) - down(Key::A), closer = down(Key::E) - down(Key::Q), up = down(Key::W) - down(Key::S);
  for (const auto& [id, p] : pads_) {
    turn += p.x, up -= p.y;
    closer += (p.closer ? 1.0f : 0.0f) - (p.away ? 1.0f : 0.0f);
  }
  look_.turn = std::remainder(look_.turn + std::clamp(turn, -1.0f, 1.0f) * kTurn * dt, 6.2831853f);
  look_.closer = std::clamp(look_.closer + std::clamp(closer, -1.0f, 1.0f) * kCloser * dt, 0.0f, 1.0f);
  look_.up = std::clamp(look_.up + std::clamp(up, -1.0f, 1.0f) * kCloser * dt, -1.0f, 1.0f);
  look_.staged = OwnScreen() == Own::There;
  if (standing_) standing_->Step(look_, dt);
  if (dressed_) dressed_->Update(standing_.get(), look_, Changing(), dt);
}

const std::vector<launcher::OutfitSource::Row>& OutfitRoom::List(int id) {
  if (listedOnce_ && id == listed_) return rows_;
  listedOnce_ = true;
  listed_ = id;
  rows_.clear();
  for (online::Wardrobe::Entry& e : wardrobe_->List(id)) {
    rows_.push_back({.id = e.id, .name = std::move(e.name), .opens = e.opens, .worn = e.worn, .allowed = e.allowed});
    if (e.picture >= 0 && static_cast<size_t>(e.picture) < pictures_.size()) rows_.back().picture = &pictures_[static_cast<size_t>(e.picture)];
  }
  return rows_;
}

bool OutfitRoom::Press(int id) {
  if (!wardrobe_->Press(id)) return false;
  listedOnce_ = false;
  worn_ = wardrobe_->Outfit();
  return true;
}

const render::CanvasImage* OutfitRoom::Picture(Vec2 screen, const Rect& area, int openList, int row) {
  look_.list = openList, look_.entry = row;
  stage_ = area;
  if (!canDraw_ || !standing_) return nullptr;
  figure_.Resize(screen, area);
  asked_ = true;
  picture_ = {figure_.Width(), figure_.Height(), {{figure_.Colour(), figure_.Width(), figure_.Height()}}};
  return &picture_;
}

const std::vector<launcher::OutfitSource::Spot>& OutfitRoom::DrawOwn(render::Canvas& canvas, Vec2 screen, int openList, int row) {
  look_.list = openList, look_.entry = row;
  const float left = screen.x * dressed_->MenuEnds();
  const render::CanvasImage* person = nullptr;
  if (HasStage()) stageAsked_ = true;
  else person = Picture(screen, Rect(0.0f, 0.0f, screen.x, screen.y), openList, row);
  stage_ = Rect(left, 0.0f, screen.x - left, screen.y);
  return dressed_->DrawMenu(canvas, screen, openList, row, wardrobe_->List(openList), worn_, person, buttons_);
}

void OutfitRoom::Draw(rhi::CommandList& cl, const Rect& screen) {
  stagePainted_ = stageAsked_ && dressed_;
  if (stagePainted_) dressed_->Draw(cl, screen);
  else if (asked_ && standing_) figure_.Draw(cl, standing_->Now());
  asked_ = stageAsked_ = false;
}

}  // namespace ssx::app
