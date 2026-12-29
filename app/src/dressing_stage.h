#pragma once

#include "ssx/launcher/outfit_screen.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"
#include "ssx/render/button_images.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::app {

// Draws a character's game's own screen for dressing them (online::DressingRoom): its stage, if it has one, with them on it
// under the launcher's canvas, and its menu on that.
class DressingStage {
public:
  explicit DressingStage(rhi::Device& device) : device_(device), renderer_(device) {}
  ~DressingStage();
  DressingStage(const DressingStage&) = delete;
  DressingStage& operator=(const DressingStage&) = delete;

  bool HasStage() const { return room_->Stage() != nullptr; }
  float MenuEnds() const { return room_->MenuEnds(); }
  bool Init(std::unique_ptr<online::DressingRoom> room, std::string name);
  // Who is dressed, whenever they wear something else.
  bool SetDressed(const online::Figure& figure);

  // Whether mods have something for them, and what of it they wear.
  void SetMods(bool any, std::string worn) { hasMods_ = any, mod_ = std::move(worn); }
  void SetAbilities(float share) { abilities_ = share; }  // DressingRoom::View::abilities
  void SetBoard(std::string name) { board_ = std::move(name); }
  // `changing`: what was put on last isn't on them yet.
  void Update(const online::Standing* dressed, const online::Standing::Look& look, bool changing, float dt);
  // `person` is them as a picture of the whole screen, which goes into the menu when there is no stage; may be null.
  const std::vector<launcher::OutfitSource::Spot>& DrawMenu(render::Canvas& canvas, Vec2 screen, int list, int entry, std::vector<online::Wardrobe::Entry> entries, std::string outfit,
                                                                const render::CanvasImage* person, render::ButtonImages* buttons);
  bool OneByOne(int list) const { return room_->OneByOne(list); }
  // The stage, outside any render pass and before the canvas's.
  void Draw(rhi::CommandList& cl, const Rect& area);

private:
  online::DressingRoom::View Seen() const;

  rhi::Device& device_;
  online::CourseRenderer renderer_;
  std::unique_ptr<online::DressingRoom> room_;
  std::string name_;
  std::vector<render::CanvasImage> pictures_;
  i32 dressed_ = -1;  // the figure of who is dressed
  int figures_ = 0;   // of theirs so far
  std::vector<online::CourseFigure> shown_;
  bool changing_ = false;
  float abilities_ = 1.0f;
  double time_ = 0.0;
  float dt_ = 0.0f, closer_ = 0.0f, up_ = 0.0f;

  float width_ = 640.0f;
  int list_ = online::Wardrobe::kTop, entry_ = online::Wardrobe::kTop;
  std::vector<online::Wardrobe::Entry> entries_;
  std::string outfit_, mod_, board_;
  bool hasMods_ = false;
  std::vector<online::HudQuad> quads_;
  std::vector<online::DressingRoom::Spot> places_;
  std::vector<launcher::OutfitSource::Spot> spots_;
};

}  // namespace ssx::app
