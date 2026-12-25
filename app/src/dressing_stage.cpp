#include "dressing_stage.h"

#include "hud_quads.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ssx::app {

DressingStage::~DressingStage() {
  for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
}

bool DressingStage::Init(std::unique_ptr<online::DressingRoom> room, std::string name) {
  room_ = std::move(room);
  name_ = std::move(name);
  if (HasStage() && (!renderer_.Init() || !renderer_.SetCourse(*room_->Stage()))) return false;
  for (const Image& picture : room_->Pictures()) pictures_.push_back(render::MakeCanvasImage(device_, picture));
  return true;
}

// The renderer keeps every figure until its next course, so now and then it starts afresh.
bool DressingStage::Refresh() {
  figures_ = 0;
  if (!renderer_.SetCourse(*room_->Stage())) return false;
  for (size_t i = 0; i < others_.size(); ++i) {
    if (others_[i].standing) others_[i].figure = renderer_.AddFigure(kept_[i]);
  }
  return true;
}

bool DressingStage::SetDressed(const online::Figure& figure) {
  if (!HasStage()) return true;
  constexpr int kMostUnused = 8;
  if (figures_ >= kMostUnused && !Refresh()) return false;
  dressed_ = renderer_.AddFigure(figure);
  ++figures_;
  return dressed_ >= 0;
}

std::optional<std::string> DressingStage::NextOther() const {
  return others_.size() < room_->Others().size() ? std::optional(room_->Others()[others_.size()].characterId) : std::nullopt;
}

void DressingStage::SetOther(online::Character character, std::unique_ptr<online::Standing> standing) {
  Other& other = others_.emplace_back();
  other.standing = std::move(standing);
  kept_.push_back(std::move(character.figure));
  if (other.standing) other.figure = renderer_.AddFigure(kept_.back());
}

online::DressingRoom::View DressingStage::Seen() const { return {.width = width_, .name = name_, .list = list_, .entry = entry_, .entries = entries_, .changing = changing_}; }

void DressingStage::Update(const online::Standing* dressed, const online::Standing::Look& look, bool changing, float dt) {
  time_ += dt;
  dt_ = dt;
  closer_ = look.closer, up_ = look.up;
  changing_ = changing;
  room_->Step(Seen(), dt);
  if (!HasStage()) return;
  shown_.clear();
  const auto add = [&](const online::DressingRoom::Person& person, const online::Standing* standing, i32 figure) {
    online::CourseFigure& to = shown_.emplace_back();
    to.shown = standing && figure >= 0;
    if (!to.shown) return;
    to.figure = figure;
    for (const online::Placement& bone : standing->Now().bones) to.bones.push_back(online::Combine(bone, person.place));
    to.shapes = standing->Now().shapes;
    to.board = person.place;
    to.light = person.light;
  };
  add(room_->Dressed(), dressed, dressed_);
  for (size_t i = 0; i < others_.size(); ++i) {
    if (others_[i].standing) others_[i].standing->Step({.waits = true, .staged = true}, dt);
    add(room_->Others()[i], others_[i].standing.get(), others_[i].figure);
  }
  renderer_.SetFigures(shown_);
  renderer_.SetThings(room_->Things());
}

const std::vector<launcher::OutfitSource::Spot>& DressingStage::DrawMenu(render::Canvas& canvas, Vec2 screen, int list, int entry, std::vector<online::Wardrobe::Entry> entries,
                                                                             const render::CanvasImage* person) {
  const HudFit fit(screen);
  width_ = std::max(fit.width, 640.0f);
  list_ = list, entry_ = entry;
  entries_ = std::move(entries);
  quads_.clear(), places_.clear(), spots_.clear();
  room_->Draw(Seen(), quads_, places_);
  if (person && !HasStage()) {
    const std::span<const online::HudQuad> all(quads_);
    const auto over = std::find_if(all.begin(), all.end(), [&](const online::HudQuad& q) { return q.layer >= room_->Layer(); });
    const size_t behind = static_cast<size_t>(over - all.begin());
    DrawHudQuads(canvas, fit, all.first(behind), pictures_);
    canvas.DrawImage(*person, Rect(0.0f, 0.0f, screen.x, screen.y));
    DrawHudQuads(canvas, fit, all.subspan(behind), pictures_);
  } else {
    DrawHudQuads(canvas, fit, quads_, pictures_);
  }
  for (const online::DressingRoom::Spot& p : places_) {
    using From = online::DressingRoom::Spot::Does;
    using To = launcher::OutfitSource::Spot::Does;
    const To does = p.does == From::Previous ? To::Previous : p.does == From::Next ? To::Next : p.does == From::Accept ? To::Accept : p.does == From::Back ? To::Back : To::Row;
    spots_.push_back({does, p.entry, fit.Place(p.at, p.size), p.shown});
  }
  return spots_;
}

void DressingStage::Draw(rhi::CommandList& cl, const Rect& area) {
  online::CameraView view = room_->Camera();
  // Straight towards them, as far as the player likes, from their feet to their head.
  constexpr float kNearest = 0.6f;  // of the way
  const online::Vec3 to = room_->Dressed().place.offset + online::Vec3{0.0f, 0.0f, 1.0f + 0.6f * up_};
  view.position = view.position + (to - view.position) * (closer_ * kNearest);
  // The game's angle is for a picture 4:3: a narrower one keeps what is seen from side to side.
  if (const float narrow = (4.0f / 3.0f) * area.h / std::max(area.w, 1.0f); narrow > 1.0f) view.fieldOfView = 2.0f * std::atan(std::tan(view.fieldOfView * 0.5f) * narrow);
  renderer_.Prepare(cl, view, area, time_, dt_);
  renderer_.Draw(cl, view, area);
}

}  // namespace ssx::app
