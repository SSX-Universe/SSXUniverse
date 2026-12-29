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

bool DressingStage::SetDressed(const online::Figure& figure) {
  if (!HasStage()) return true;
  // The renderer keeps every figure until its next course, so now and then it starts afresh.
  constexpr int kMostUnused = 8;
  if (figures_ >= kMostUnused) {
    figures_ = 0;
    if (!renderer_.SetCourse(*room_->Stage())) return false;
  }
  dressed_ = renderer_.AddFigure(figure);
  ++figures_;
  return dressed_ >= 0;
}

online::DressingRoom::View DressingStage::Seen() const { return {.width = width_, .name = name_, .list = list_, .entry = entry_, .entries = entries_, .outfit = outfit_, .mods = hasMods_, .mod = mod_, .board = board_, .abilities = abilities_, .changing = changing_}; }

void DressingStage::Update(const online::Standing* dressed, const online::Standing::Look& look, bool changing, float dt) {
  time_ += dt;
  dt_ = dt;
  closer_ = look.closer, up_ = look.up;
  changing_ = changing;
  room_->Step(Seen(), dt);
  if (!HasStage()) return;
  shown_.clear();
  if (online::CourseFigure& to = shown_.emplace_back(); dressed && dressed_ >= 0) {
    const online::DressingRoom::Person person = room_->Dressed();
    to.shown = true;
    to.figure = dressed_;
    for (const online::Placement& bone : dressed->Now().bones) to.bones.push_back(online::Combine(bone, person.place));
    to.shapes = dressed->Now().shapes;
    to.board = person.place;
    to.light = person.light;
  } else {
    to.shown = false;
  }
  renderer_.SetFigures(shown_);
  renderer_.SetThings(room_->Things());
}

const std::vector<launcher::OutfitSource::Spot>& DressingStage::DrawMenu(render::Canvas& canvas, Vec2 screen, int list, int entry, std::vector<online::Wardrobe::Entry> entries, std::string outfit,
                                                                             const render::CanvasImage* person, render::ButtonImages* buttons) {
  const HudFit fit(screen);
  width_ = std::max(fit.width, 640.0f);
  list_ = list, entry_ = entry;
  entries_ = std::move(entries);
  outfit_ = std::move(outfit);
  quads_.clear(), places_.clear(), spots_.clear();
  room_->Draw(Seen(), quads_, places_);
  if (person && !HasStage()) {
    const std::span<const online::HudQuad> all(quads_);
    const auto over = std::find_if(all.begin(), all.end(), [&](const online::HudQuad& q) { return q.layer >= room_->Layer(); });
    const size_t behind = static_cast<size_t>(over - all.begin());
    DrawHudQuads(canvas, fit, all.first(behind), pictures_, buttons);
    canvas.DrawImage(*person, Rect(0.0f, 0.0f, screen.x, screen.y));
    DrawHudQuads(canvas, fit, all.subspan(behind), pictures_, buttons);
  } else {
    DrawHudQuads(canvas, fit, quads_, pictures_, buttons);
  }
  for (const online::DressingRoom::Spot& p : places_) {
    using From = online::DressingRoom::Spot::Does;
    using To = launcher::OutfitSource::Spot::Does;
    const To does = p.does == From::Previous ? To::Previous : p.does == From::Next ? To::Next : p.does == From::Accept ? To::Accept : p.does == From::Back ? To::Back : p.does == From::Leave ? To::Leave : p.does == From::Mods ? To::Mods : To::Row;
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
