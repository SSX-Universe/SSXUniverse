#pragma once

#include "ssx/core/math.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/free_camera.h"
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

// An SSX Online event on the launcher's window. So far that is a look around its course with a free camera: the course
// loads on a thread of its own while the window keeps drawing.
//   controller  left stick moves, right stick looks, triggers go down and up, A or RB is faster, B or Start leaves
//   keyboard    W A S D move, arrows look, Q and E go down and up, Space is faster, Escape leaves
//   mouse       hold the left button to look
class OnlineView {
public:
  enum class State { Loading, Showing, Failed };

  OnlineView(rhi::Device& device, std::unique_ptr<online::Content> content, std::string courseId);
  ~OnlineView();  // waits for a course that is still loading

  void OnEvent(const platform::Event& event);
  // Once a frame, before drawing.
  State Update(float dt);
  const std::string& Error() const { return error_; }  // Failed
  bool LeaveRequested() const { return leave_; }
  // Puts the camera somewhere (test runs).
  void SetCamera(const online::CameraView& view) { fixedView_ = std::make_unique<online::CameraView>(view); }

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
    bool fast = false;
  };
  Pad& FindPad(u32 id);
  online::FreeCameraInput ReadInput() const;
  const online::CameraView& View() const { return fixedView_ ? *fixedView_ : camera_.View(); }

  std::unique_ptr<online::Content> content_;
  std::string courseId_;
  online::CourseRenderer renderer_;
  online::FreeCamera camera_;
  double time_ = 0.0;  // the course's, from when it first showed
  std::unique_ptr<online::CameraView> fixedView_;

  // The loader's until `loaded_`, then the view's.
  online::Course course_;
  std::string error_;
  bool ok_ = false;
  std::atomic<bool> loaded_{false};
  std::thread loader_;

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
