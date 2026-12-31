#pragma once

#include "ssx/host/host_api.h"
#include "ssx/rhi/device.h"

#include <memory>
#include <string>

namespace ssx::host {

// Draws a game module's frames (SsxGfxFrame, host_api.h) through the RHI: its textures, its draws with
// fixed-function state (pipelines made as each combination of state first appears), its full-screen passes, and the
// finished picture into the launcher's window. Main thread only.
class GfxPlayer {
public:
  explicit GfxPlayer(rhi::Device& device);
  ~GfxPlayer();
  GfxPlayer(const GfxPlayer&) = delete;
  GfxPlayer& operator=(const GfxPlayer&) = delete;

  // Creates the shaders (host/shaders).
  bool Init();

  // The frame is drawn this many times its own size (1..8).
  void SetRenderScale(int scale);
  // How DrawPicture shows the picture: `brightness` 1 as it is, less for darker, more lifts the dark parts and keeps white;
  // `sharpness` 0 (as it is) to 1.
  void SetLook(float brightness, float sharpness);
  // The smallest scale at which the game's frames have at least the pixels of a picture of this size, which it is to be
  // shown in.
  int ScaleToFill(float width, float height) const;
  // The size of the last frame in its own pixels; 0 before the first.
  void FrameSize(int& width, int& height) const;

  // Plays a frame: its texture commands, its uploads and its passes. Outside a render pass.
  void Play(rhi::CommandList& cl, const SsxGfxFrame& frame);

  // Lets go of the meshes: the module that made them has ended, and the next has its own.
  void ForgetMeshes();

  // Whether a picture has been made yet, and its aspect (width / height as the game shows it).
  bool HasPicture() const;
  // The last picture, and the depth its frame was drawn with (1 - the frame's own z, so 0 is near): for drawing more
  // over it elsewhere.
  rhi::TextureHandle PictureTexture() const;
  rhi::TextureHandle DepthTexture() const;

  // Draws the last picture into the open backbuffer pass over (x, y, width, height) pixels, then sets the viewport
  // and scissor back to the whole backbuffer.
  void DrawPicture(rhi::CommandList& cl, float x, float y, float width, float height);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ssx::host
