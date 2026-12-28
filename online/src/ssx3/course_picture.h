#pragma once

// An SSX 3 course as the game draws it (online/include/ssx/online/course_picture.h): its world draws a frame with the
// game's own code (CourseWorld::Draw), which the engine's frame player (host/gfx_player.h) turns into a picture and a depth
// for SSX Online to draw the riders over.
#include "ssx/host/gfx_player.h"
#include "ssx/online/course_picture.h"

#include <functional>

namespace ssx::online::ssx3 {

class CourseWorld;

class GamePicture final : public online::CoursePicture {
public:
  // `world` is drawn while the race's game is entered (`enter`), from a camera whose near and far planes (cm) `planes`
  // gives.
  GamePicture(rhi::Device& device, CourseWorld& world, std::function<void()> enter, std::function<void(size_t, float&, float&)> planes);
  bool Draw(rhi::CommandList& cl, const online::CameraView& view, float aspect, float between, size_t number) override;
  online::CourseShot Shot() const override { return shot_; }

private:
  host::GfxPlayer player_;
  CourseWorld& world_;
  std::function<void()> enter_;
  std::function<void(size_t, float&, float&)> planes_;
  u64 number_;
  bool ready_ = false;
  online::CourseShot shot_;
};

}  // namespace ssx::online::ssx3
