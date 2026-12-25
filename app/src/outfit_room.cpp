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

OutfitRoom::OutfitRoom(rhi::Device& device, std::unique_ptr<online::Content> content, std::unique_ptr<online::Wardrobe> wardrobe, std::string characterId, std::string name)
    : device_(device), content_(std::move(content)), wardrobe_(std::move(wardrobe)), characterId_(std::move(characterId)), name_(std::move(name)), figure_(device) {
  for (const Image& image : wardrobe_->Pictures()) pictures_.push_back(render::MakeCanvasImage(device_, image));
  worn_ = wardrobe_->Outfit();
  canDraw_ = figure_.Init();
  if (!canDraw_) log::Error("The outfits' characters can't be drawn");
  failed_ = !canDraw_;
  if (content_->HasDressingRoom()) wantsStage_ = Own::Coming;
  if (canDraw_) Load(Loads::Outfit, characterId_, worn_);
}

OutfitRoom::~OutfitRoom() {
  if (loader_.joinable()) loader_.join();
  for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
}

void OutfitRoom::Load(Loads what, std::string characterId, std::string outfit) {
  loads_ = what;
  loadingId_ = std::move(characterId), loading_ = std::move(outfit);
  loaded_ = false;
  loader_ = std::thread([this] {
    error_.clear();
    nextStanding_.reset();
    if (loads_ == Loads::Room) nextRoom_ = content_->LoadDressingRoom(loadingId_, &error_);
    else nextStanding_ = online::LoadStanding(*content_, loadingId_, loading_, nextCharacter_, &error_);
    loaded_ = true;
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

void OutfitRoom::TakeLoaded() {
  if (!loader_.joinable() || !loaded_) return;
  loader_.join();
  if (loads_ == Loads::Room) {
    auto stage = std::make_unique<DressingStage>(device_);
    if (nextRoom_ && stage->Init(std::move(nextRoom_), name_) && stage->SetDressed(character_.figure)) {
      dressed_ = std::move(stage);
    } else {
      log::Warn("{}'s own game's outfit screen can't be shown: {}", name_, error_.empty() ? "it can't be drawn" : error_);
      wantsStage_ = Own::None;
    }
    nextRoom_.reset();
  } else if (loads_ == Loads::Other) {
    if (!nextStanding_) log::Warn("{} can't be shown on the outfit screen: {}", loadingId_, error_);
    dressed_->SetOther(std::move(nextCharacter_), std::move(nextStanding_));
  } else {
    shown_ = loading_;
    failed_ = !nextStanding_ || !figure_.SetFigure(nextCharacter_.figure, nextStanding_->Pictures());
    if (failed_) {
      log::Warn("{} can't be shown in this outfit: {}", name_, error_);
    } else {
      if (standing_) nextStanding_->Follow(*standing_);
      standing_ = std::move(nextStanding_);
      character_ = std::move(nextCharacter_);
      if (dressed_ && !dressed_->SetDressed(character_.figure)) dressed_.reset(), wantsStage_ = Own::None;
    }
  }
  nextStanding_.reset();
  nextCharacter_ = {};
}

void OutfitRoom::Update(float dt) {
  TakeLoaded();
  if (canDraw_ && !loader_.joinable()) {
    if (worn_ != shown_) Load(Loads::Outfit, characterId_, worn_);
    else if (wantsStage_ != Own::None && !dressed_ && standing_) Load(Loads::Room, characterId_, {});
    else if (const auto other = dressed_ ? dressed_->NextOther() : std::nullopt) Load(Loads::Other, *other, {});
  }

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
  look_.staged = HasStage();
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
  return dressed_->DrawMenu(canvas, screen, openList, row, wardrobe_->List(openList), person);
}

void OutfitRoom::Draw(rhi::CommandList& cl, const Rect& screen) {
  stagePainted_ = stageAsked_ && dressed_;
  if (stagePainted_) dressed_->Draw(cl, screen);
  else if (asked_ && standing_) figure_.Draw(cl, standing_->Now());
  asked_ = stageAsked_ = false;
}

}  // namespace ssx::app
