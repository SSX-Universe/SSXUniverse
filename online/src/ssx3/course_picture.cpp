#include "course_picture.h"

#include "course_world.h"
#include "port/graphics_native.h"
#include "ssx/core/log.h"

namespace ssx::online::ssx3 {

namespace {
// Pictures are numbered as they are made, and whose meshes the game's code holds.
u64 gPictures = 0, gMeshesOf = 0;
}  // namespace

GamePicture::GamePicture(rhi::Device& device, CourseWorld& world, std::function<void()> enter, std::function<void(size_t, float&, float&)> planes)
    : player_(device), world_(world), enter_(std::move(enter)), planes_(std::move(planes)), number_(++gPictures) {
  ready_ = player_.Init();
  if (!ready_) log::Error("SSX Online: SSX 3's course can't be drawn: the frame player doesn't start");
}

bool GamePicture::Draw(rhi::CommandList& cl, const online::CameraView& view, float aspect, float between, size_t number) {
  if (!ready_) return false;
  enter_();
  // The game's code holds one set of meshes, which are in the player of whichever picture was drawn last.
  if (gMeshesOf != number_) {
    gMeshesOf = number_;
    game::port::gfx::meshes_anew();
    player_.ForgetMeshes();
  }
  float nearCm = 30.0f, farCm = 100000.0f;
  planes_(number, nearCm, farCm);
  float depthNear = 1.0f, depthFar = 0.0f;
  online::CourseGlow glow;
  online::CourseTint tint;
  const SsxGfxFrame* frame = world_.Draw(static_cast<int>(number), view, aspect, between, nearCm, farCm, &depthNear, &depthFar, &glow, &tint);
  if (!frame) return false;
  player_.Play(cl, *frame);
  // The game's own sun flares, light halos, fog volumes, falling snow and crowds' flashes (visualfx/sunfx, lensfx, fog,
  // snowfall, main/crowdman2d) are in its picture.
  shot_ = {player_.PictureTexture(), player_.DepthTexture(), depthNear, depthFar,
           {.sun = true, .halos = true, .fog = true, .snowfall = true, .flashes = true, .emitters = true}, glow, tint};
  return player_.HasPicture();
}

}  // namespace ssx::online::ssx3
