#include "picture.h"

#include "ssx/rhi/embedded_shader.h"

#include <algorithm>

SSX_DECLARE_SHADER(course_post)

namespace ssx::online {
namespace {

constexpr u32 kCopySize = 256;        // the largest copy for the glow, square whatever the picture's shape
constexpr float kBlurStep = 2.0f;     // how far from the middle a blur's taps are, in pixels of its source
constexpr float kMaxTaps = 8.0f;      // a side: enough for a picture of 4096 pixels

struct PostUniforms {
  i32 step = 0;
  float taps = 1.0f;
  float tapSize[2] = {};
  float threshold = 0.0f;
  float gain = 1.0f;
  float wide = 0.0f;
  float widest = 0.0f;
  float tintScale[3] = {1.0f, 1.0f, 1.0f};
  float picture = 1.0f;
  float tintAdd[3] = {};
  float mirrored = 0.0f;
  float look[4] = {0.0f, 1.0f, 1.0f, 0.0f};
};

}  // namespace

Picture::~Picture() {
  for (const rhi::TextureHandle t : {colour_, depth_, copies_[0], copies_[1], copies_[2], copies_[3], shown_[0], shown_[1]}) {
    if (t) device_.DestroyTexture(t);
  }
  if (sampler_) device_.DestroySampler(sampler_);
  for (const rhi::PipelineHandle p : {copyPipeline_, showPipeline_}) {
    if (p) device_.DestroyPipeline(p);
  }
  if (vertexShader_) device_.DestroyShader(vertexShader_);
  if (fragmentShader_) device_.DestroyShader(fragmentShader_);
}

bool Picture::Init() {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_post), 0, 0, vertexShader_)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course_post), 3, 1, fragmentShader_)) return false;
  rhi::GraphicsPipelineDesc desc;
  desc.vertexShader = vertexShader_;
  desc.fragmentShader = fragmentShader_;
  desc.colorFormat = kFormat;
  desc.debugName = "course glow";
  copyPipeline_ = device_.CreateGraphicsPipeline(desc);
  desc.colorFormat = device_.GetBackbufferFormat();
  desc.debugName = "course picture";
  showPipeline_ = device_.CreateGraphicsPipeline(desc);
  sampler_ = device_.CreateSampler({.debugName = "course picture sampler"});
  for (u32 i = 0; i < kCopies; ++i) {
    copies_[i] = device_.CreateTexture({.width = kCopySize >> i, .height = kCopySize >> i, .format = kFormat,
                                        .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget, .debugName = "course glow copy"});
    if (!copies_[i]) return false;
  }
  return copyPipeline_.IsValid() && showPipeline_.IsValid() && sampler_.IsValid();
}

void Picture::Resize(u32 width, u32 height) {
  width = std::max(width, 1u);
  height = std::max(height, 1u);
  if (colour_ && width == width_ && height == height_) return;
  if (colour_) device_.DestroyTexture(colour_);
  if (depth_) device_.DestroyTexture(depth_);
  colour_ = device_.CreateTexture({.width = width, .height = height, .format = kFormat,
                                   .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget, .debugName = "course picture"});
  depth_ = device_.CreateTexture({.width = width, .height = height, .format = rhi::Format::D32_Float,
                                  .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::DepthTarget, .debugName = "course depth"});
  for (rhi::TextureHandle& t : shown_) {
    if (t) device_.DestroyTexture(t);
    t = {};
  }
  hasLast_ = false;
  width_ = width;
  height_ = height;
}

void Picture::Show(rhi::CommandList& cl, const CourseGlow& glow, const CourseTint& tint, const Rect& area, bool mirrored, bool over) {
  const auto draw = [&](rhi::PipelineHandle pipeline, rhi::TextureHandle source, const PostUniforms& u) {
    const rhi::TextureSamplerBinding bindings[3] = {{source, sampler_}, {copies_[2], sampler_}, {copies_[3], sampler_}};
    // A copy can't be bound while it is drawn into; the steps that make them only look at the source.
    const rhi::TextureSamplerBinding making[3] = {{source, sampler_}, {source, sampler_}, {source, sampler_}};
    cl.SetPipeline(pipeline);
    cl.SetFragmentSamplers(0, u.step == 2 ? bindings : making, 3);
    cl.PushFragmentUniforms(0, &u, sizeof(u));
    cl.Draw(3, 0);
  };
  PostUniforms u;
  rhi::TextureHandle picture = colour_;
  if (last_ > 0.0f) {
    for (rhi::TextureHandle& t : shown_) {
      if (!t) t = device_.CreateTexture({.width = width_, .height = height_, .format = kFormat,
                                         .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget, .debugName = "course picture shown"});
    }
    const u32 next = 1 - newest_;
    u.step = 3;
    u.picture = hasLast_ ? std::min(last_, 1.0f) : 0.0f;
    const rhi::TextureHandle before = hasLast_ ? shown_[newest_] : colour_;
    const rhi::TextureSamplerBinding both[3] = {{colour_, sampler_}, {before, sampler_}, {colour_, sampler_}};
    cl.BeginRendering({.color = shown_[next], .colorLoad = rhi::LoadOp::DontCare});
    cl.SetPipeline(copyPipeline_);
    cl.SetFragmentSamplers(0, both, 3);
    cl.PushFragmentUniforms(0, &u, sizeof(u));
    cl.Draw(3, 0);
    cl.EndRendering();
    picture = shown_[newest_ = next];
    u = {};
  }
  hasLast_ = last_ > 0.0f;
  if (glow.wide > 0.0f || glow.widest > 0.0f) {
    // The whole picture counts, so a pixel of the first copy takes as many taps as it covers, each worth 2 x 2.
    u.taps = std::clamp(static_cast<float>((std::max(width_, height_) + kCopySize * 2 - 1) / (kCopySize * 2)), 1.0f, kMaxTaps);
    u.tapSize[0] = u.tapSize[1] = 1.0f / (static_cast<float>(kCopySize) * u.taps);
    u.threshold = glow.threshold;
    u.gain = glow.gain;
    for (u32 i = 0; i < kCopies; ++i) {
      cl.BeginRendering({.color = copies_[i], .colorLoad = rhi::LoadOp::DontCare});
      draw(copyPipeline_, i == 0 ? picture : copies_[i - 1], u);
      cl.EndRendering();
      u.step = 1;
      u.gain = glow.blurGain;
      u.tapSize[0] = u.tapSize[1] = kBlurStep / static_cast<float>(kCopySize >> i);
    }
  }
  u = {};
  u.step = 2;
  u.mirrored = mirrored ? 1.0f : 0.0f;
  u.picture = glow.picture;
  u.wide = glow.wide;
  u.widest = glow.widest;
  std::copy_n(look_, 4, u.look);
  const float scale[3] = {tint.scale.x, tint.scale.y, tint.scale.z}, add[3] = {tint.add.x, tint.add.y, tint.add.z};
  std::copy_n(scale, 3, u.tintScale);
  std::copy_n(add, 3, u.tintAdd);
  cl.BeginRendering({.colorLoad = over ? rhi::LoadOp::Load : rhi::LoadOp::Clear, .clear = {0.0f, 0.0f, 0.0f, 1.0f}});
  if (area.w >= 1.0f && area.h >= 1.0f) {
    cl.SetViewport(area.x, area.y, area.w, area.h);
    cl.SetScissor(static_cast<i32>(area.x), static_cast<i32>(area.y), static_cast<u32>(area.w), static_cast<u32>(area.h));
    draw(showPipeline_, picture, u);
  }
  cl.EndRendering();
}

}  // namespace ssx::online
