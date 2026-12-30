#include "loading_view.h"

#include "hud_quads.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <utility>

namespace ssx::app {

LoadingView::LoadingView(rhi::Device& device, Make make) : device_(device) {
  thread_ = std::thread([this, make = std::move(make)] {
    std::string why;
    screen_ = make(&why);
    if (!screen_ && !why.empty()) log::Warn("SSX Online: a plain loading screen, as the game's own can't be read: {}", why);
    read_ = true;
  });
}

LoadingView::~LoadingView() {
  if (thread_.joinable()) thread_.join();
  for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
}

bool LoadingView::Draw(render::Canvas& canvas, Vec2 size, float dt, float reached, float next, const std::string& says, const std::vector<std::string>& look) {
  canvas.FillRect(Rect(0, 0, size.x, size.y), Color(0, 0, 0, 1));
  if (!read_) return true;
  if (thread_.joinable()) {
    thread_.join();
    if (screen_) {
      for (const Image& picture : screen_->Pictures()) pictures_.push_back(render::MakeCanvasImage(device_, picture));
    }
  }
  if (!screen_) return false;
  screen_->SetLook(look);
  if (!std::exchange(up_, true)) screen_->Begin(), behind_ = 1.0f / 60.0f, done_ = 0.0f;

  // It hurries to what is done, and goes on slowly from there, never quite to the next part.
  dt = std::min(dt, 0.1f);
  done_ += std::max(reached - done_, 0.0f) * std::min(dt * 8.0f, 1.0f);
  done_ += std::max(next * 0.95f - done_, 0.0f) * std::min(dt * 0.4f, 1.0f);
  const HudFit fit(size);
  const online::LoadingScreen::View view{fit.width, reached >= 1.0f ? 1.0f : done_, says};
  for (behind_ += dt; behind_ >= 1.0f / 60.0f; behind_ -= 1.0f / 60.0f) screen_->Step(view);
  quads_.clear();
  screen_->Draw(view, quads_);
  DrawHudQuads(canvas, fit, quads_, pictures_, nullptr);
  return true;
}

}  // namespace ssx::app
