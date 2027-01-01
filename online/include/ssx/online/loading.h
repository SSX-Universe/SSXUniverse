#pragma once

#include "ssx/core/image.h"
#include "ssx/online/options.h"

#include <algorithm>
#include <span>
#include <string>
#include <vector>

namespace ssx::online {

struct HudQuad;  // hud.h

// What a course's own game tells about it, in its own words (UTF-8). What it doesn't tell is empty.
struct CourseFacts {
  std::string location, difficulty, drop, length;
  int level = -1;  // how hard it is, 0 to 2; below 0 for unknown
  Image photo;     // of the course, with neither its name nor a frame nor any effect of that game's screens on it
};

// What is being loaded, for a screen that says so. The course and the rider may be another game's than the one that is played.
struct LoadingEvent {
  std::string courseId, course;  // its content id, and its name in UTF-8
  std::string riderId, rider;
  EventKind kind = EventKind::Race;
  bool mirrored = false;
  CourseFacts facts;
  Image riderPicture;  // as lists show it; may be empty
};

// The middle of a picture, cut to a shape that is `wide` times as wide as it is high.
inline Image CutTo(const Image& from, float wide) {
  if (from.Empty() || wide <= 0.0f) return {};
  const u32 w = std::clamp(static_cast<u32>(static_cast<float>(from.height) * wide), 1u, from.width);
  const u32 h = std::clamp(static_cast<u32>(static_cast<float>(from.width) / wide), 1u, from.height);
  return Crop(from, (from.width - w) / 2, (from.height - h) / 2, w, h);
}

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
