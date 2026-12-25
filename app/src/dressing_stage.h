#pragma once

#include "ssx/launcher/outfit_screen.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ssx::app {

// Draws a character's game's own screen for dressing them (online::DressingRoom): its stage, if it has one, with everybody on
// it under the launcher's canvas, and its menu on that.
class DressingStage {
public:
  explicit DressingStage(rhi::Device& device) : device_(device), renderer_(device) {}
  ~DressingStage();
  DressingStage(const DressingStage&) = delete;
  DressingStage& operator=(const DressingStage&) = delete;

  bool HasStage() const { return room_->Stage() != nullptr; }
  float MenuEnds() const { return room_->MenuEnds(); }
  bool Init(std::unique_ptr<online::DressingRoom> room, std::string name);
  // Who is dressed, whenever they wear something else, and somebody else who is there.
  bool SetDressed(const online::Figure& figure);
  std::optional<std::string> NextOther() const;  // whom to load next
  void SetOther(online::Character character, std::unique_ptr<online::Standing> standing);  // without them: nobody stands there

  // `changing`: what was put on last isn't on them yet.
  void Update(const online::Standing* dressed, const online::Standing::Look& look, bool changing, float dt);
  // `person` is them as a picture of the whole screen, which goes into the menu when there is no stage; may be null.
  const std::vector<launcher::OutfitSource::Spot>& DrawMenu(render::Canvas& canvas, Vec2 screen, int list, int entry, std::vector<online::Wardrobe::Entry> entries,
                                                                const render::CanvasImage* person);
  bool OneByOne(int list) const { return room_->OneByOne(list); }
  // The stage, outside any render pass and before the canvas's.
  void Draw(rhi::CommandList& cl, const Rect& area);

private:
  struct Other {
    std::unique_ptr<online::Standing> standing;
    i32 figure = -1;
  };
  bool Refresh();
  online::DressingRoom::View Seen() const;

  rhi::Device& device_;
  online::CourseRenderer renderer_;
  std::unique_ptr<online::DressingRoom> room_;
  std::string name_;
  std::vector<render::CanvasImage> pictures_;
  i32 dressed_ = -1;  // the figure of who is dressed
  int figures_ = 0;   // of theirs so far
  std::vector<online::Figure> kept_;  // the others'
  std::vector<Other> others_;         // as many as are loaded, in the room's order
  std::vector<online::CourseFigure> shown_;
  bool changing_ = false;
  double time_ = 0.0;
  float dt_ = 0.0f, closer_ = 0.0f, up_ = 0.0f;

  float width_ = 640.0f;
  int list_ = online::Wardrobe::kTop, entry_ = online::Wardrobe::kTop;
  std::vector<online::Wardrobe::Entry> entries_;
  std::vector<online::HudQuad> quads_;
  std::vector<online::DressingRoom::Spot> places_;
  std::vector<launcher::OutfitSource::Spot> spots_;
};

}  // namespace ssx::app
