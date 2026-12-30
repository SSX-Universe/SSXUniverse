#pragma once

#include "ssx/core/image.h"
#include "ssx/online/options.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::online {

struct HudQuad;  // hud.h

// What a course's own game tells about it, in its own words (UTF-8). What it doesn't tell is empty.
struct CourseFacts {
  std::string location, difficulty, drop, length;
  int level = -1;  // how hard it is, 0 to 2; below 0 for unknown
};

// What is being loaded, for a screen that says so. The course and the rider may be another game's than the one that is played.
struct LoadingEvent {
  std::string courseId, course;  // its content id, and its name in UTF-8
  std::string riderId, rider;
  EventKind kind = EventKind::Race;
  CourseFacts facts;
  Image coursePicture, riderPicture;  // as lists show them; may be empty
};

// What a game shows while a race of its is loaded. Like a race display it reads its pictures from the player's install and
// lays them out, and the engine only draws them, over black. It is made on one thread and used on another afterwards.
class LoadingScreen {
public:
  struct View {
    float width = 640.0f;  // of a screen that is 480 high
    float done = 0.0f;     // 0 to 1
    std::string says;      // what there is to wait for; empty while it just loads
  };

  virtual ~LoadingScreen() = default;
  virtual const std::vector<Image>& Pictures() const = 0;
  // As Hud::SetLook.
  virtual void SetLook(std::span<const std::string> chosen) { (void)chosen; }
  // Comes up, from its beginning.
  virtual void Begin() = 0;
  virtual void Step(const View& view) = 0;  // a 60th of a second
  // Adds what is to be drawn, what comes first furthest back.
  virtual void Draw(const View& view, std::vector<HudQuad>& out) const = 0;
};

}  // namespace ssx::online
