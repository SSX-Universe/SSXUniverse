#pragma once

#include "ssx/core/math.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/style.h"
#include "ssx/platform/event.h"
#include "ssx/render/canvas.h"
#include "ssx/rhi/device.h"
#include "ssx/ui/theme.h"

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// An SSX Online event on the launcher's window. So far that is one rider on its course, with no one to race: the course
// loads on a thread of its own while the window keeps drawing. Start or Escape leaves; Y or C changes between riding and
// a camera that flies anywhere.
//   riding      left stick or directional pad steers, forward crouches, back brakes; hold A and let go to jump; X boosts;
//               Back puts the rider back on the course. On the keyboard: W A S D or arrows, Space, E, R
//   flying      left stick moves, right stick looks, triggers go down and up, A or RB is faster. On the keyboard: W A S D,
//               arrows, Q and E, Space; with the mouse, hold the left button to look
class OnlineView {
public:
  enum class State { Loading, Showing, Failed };

  OnlineView(rhi::Device& device, std::unique_ptr<online::Content> content, std::unique_ptr<online::Style> style, std::string courseId,
             std::string characterId);
  ~OnlineView();  // waits for a course that is still loading

  void OnEvent(const platform::Event& event);
  // Once a frame, before drawing.
  State Update(float dt);
  const std::string& Error() const { return error_; }  // Failed
  bool LeaveRequested() const { return leave_; }
  // Puts the camera somewhere (test runs).
  void SetCamera(const online::CameraView& view) { fixedView_ = std::make_unique<online::CameraView>(view); }
  // Rides by a script instead of the player, one step for every frame (test runs): "right@60-120,jump@200-230", with
  // the steps from and to which each of left, right, up, down, jump, boost and reset is held. False if it can't be read.
  bool SetScript(const std::string& script);

  // The words over the picture, into the canvas.
  void DrawOverlay(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const;
  // Before the frame's render passes.
  void Prepare(rhi::CommandList& cl, const Rect& area, float dt);
  // The course in the backbuffer's `area`, in a pass of its own; nothing of the frame is kept.
  void Draw(rhi::CommandList& cl, const Rect& area);

private:
  struct Pad {
    u32 id = 0;
    float axes[6] = {};  // by platform::GamepadAxis
    bool down[16] = {};
  };
  Pad& FindPad(u32 id);
  online::FreeCameraInput ReadInput() const;
  online::RideInput ReadRiding() const;
  void Ride(float dt);
  const online::CameraView& View() const { return fixedView_ ? *fixedView_ : flying_ ? camera_.View() : shown_.camera; }

  std::unique_ptr<online::Content> content_;
  std::unique_ptr<online::Style> style_;
  std::string courseId_, characterId_;
  online::CourseRenderer renderer_;
  online::FreeCamera camera_;
  double time_ = 0.0;  // the course's, from when it first showed
  std::unique_ptr<online::CameraView> fixedView_;

  // The loader's until `loaded_`, then the view's.
  online::Course course_;
  online::Ground ground_;
  online::Character character_;
  bool hasCharacter_ = false;
  std::string error_;
  bool ok_ = false;
  std::atomic<bool> loaded_{false};
  std::thread loader_;

  i32 figure_ = -1;                       // the rider's, in the renderer; -1 for the plain one
  std::unique_ptr<online::Rider> rider_;  // none if there is nothing to ride on
  online::RiderState before_, shown_;     // at the last step but one, and as drawn
  double stepsDue_ = 0.0;
  i32 steps_ = 0;
  struct Held {
    std::string what;
    i32 from = 0, to = 0;
  };
  std::vector<Held> script_;
  bool flying_ = false;

  State state_ = State::Loading;
  std::string courseName_;
  float shownFor_ = 0.0f;  // seconds since the course appeared
  bool leave_ = false;
  std::array<bool, static_cast<size_t>(platform::Key::Count)> keys_{};
  std::vector<Pad> pads_;
  bool looking_ = false;  // the mouse button is held
  Vec2 mouse_;
  Vec2 mouseMoved_;       // since the last update, in pixels
};

}  // namespace ssx::app
