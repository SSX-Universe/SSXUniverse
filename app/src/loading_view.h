#pragma once

#include "ssx/online/loading.h"
#include "ssx/online/hud.h"
#include "ssx/render/canvas.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Shows the loading screen of the game that is played (online::LoadingScreen) while a race loads.
class LoadingView {
public:
  // `make` reads it, on a thread of its own as the race itself is being read meanwhile; null with why if it can't be.
  using Make = std::function<std::unique_ptr<online::LoadingScreen>(std::string* error)>;
  LoadingView(rhi::Device& device, Make make);
  ~LoadingView();
  LoadingView(const LoadingView&) = delete;
  LoadingView& operator=(const LoadingView&) = delete;

  // False if there is none to show. Black until it is read. `reached` and `next`: how far the loading is, 0 to 1, and how far it
  // will be once what it is at now is done. `says`: what else there is to wait for.
  bool Draw(render::Canvas& canvas, Vec2 size, float dt, float reached, float next, const std::string& says, const std::vector<std::string>& look);
  // The next time it is drawn it comes up afresh.
  void Hide() { up_ = false; }
  bool Reading() const { return !read_; }  // and so nothing is seen of it yet

private:
  rhi::Device& device_;
  std::unique_ptr<online::LoadingScreen> screen_;  // the thread's until `read_`
  std::atomic<bool> read_{false};
  std::thread thread_;
  std::vector<render::CanvasImage> pictures_;
  std::vector<online::HudQuad> quads_;
  bool up_ = false;
  float behind_ = 0.0f, done_ = 0.0f;
};

}  // namespace ssx::app
