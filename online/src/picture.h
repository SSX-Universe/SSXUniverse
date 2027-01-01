#pragma once

#include <algorithm>
#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/rhi/device.h"

namespace ssx::online {

// The picture a course is drawn into, and what is done to all of it on its way to the window: glow and tint. All steps
// are plain texture copies with sums, which a CPU rasteriser can do as well.
class Picture {
public:
  static constexpr rhi::Format kFormat = rhi::Format::RGBA8_Unorm;

  explicit Picture(rhi::Device& device) : device_(device) {}
  ~Picture();
  Picture(const Picture&) = delete;
  Picture& operator=(const Picture&) = delete;

  bool Init();
  // Makes the targets this many pixels, if they aren't.
  void Resize(u32 width, u32 height);
  rhi::TextureHandle Colour() const { return colour_; }
  rhi::TextureHandle Depth() const { return depth_; }
  u32 Width() const { return width_; }
  u32 Height() const { return height_; }

  // Puts the picture into the backbuffer's `area`, the rest of which is cleared to black, or left as it is (`over`). Outside a render pass.
  void Show(rhi::CommandList& cl, const CourseGlow& glow, const CourseTint& tint, const Rect& area, bool mirrored = false, bool over = false);
  // How much of the picture shown before stays in the next one, 0 to 1. With several views to a window it has to be 0.
  void SetLast(float share) { last_ = share; }
  // As CourseRenderer::SetDisplay.
  void SetDisplay(float brightness, float sharpness) {
    look_[0] = std::clamp(sharpness, 0.0f, 1.0f), look_[1] = 1.0f / std::max(brightness, 1.0f), look_[2] = std::clamp(brightness, 0.0f, 1.0f);
  }

private:
  static constexpr u32 kCopies = 4;

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle copyPipeline_, showPipeline_;
  rhi::SamplerHandle sampler_;
  rhi::TextureHandle colour_, depth_;
  rhi::TextureHandle copies_[kCopies];  // each half the size of the one before
  // The pictures shown last, made when first asked for: the newest, which has what is left of all before it, and one to make the next in.
  rhi::TextureHandle shown_[2];
  u32 newest_ = 0;
  bool hasLast_ = false;
  float last_ = 0.0f;
  float look_[4] = {0.0f, 1.0f, 1.0f, 0.0f};  // as course_post.hlsl has it
  u32 width_ = 0, height_ = 0;
};

}  // namespace ssx::online
