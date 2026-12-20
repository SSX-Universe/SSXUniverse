#pragma once

#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"
#include "ssx/rhi/device.h"

#include <vector>

namespace ssx::online {

// A figure by itself on a see-through picture, for a menu to put where it likes. Drawn at twice the size it is shown at,
// which smooths its edges. A CPU rasteriser draws it as it does a course's figures.
class FigurePicture {
public:
  explicit FigurePicture(rhi::Device& device) : device_(device) {}
  ~FigurePicture();
  FigurePicture(const FigurePicture&) = delete;
  FigurePicture& operator=(const FigurePicture&) = delete;

  bool Init();
  // In place of the one before. False if it can't be drawn, which leaves none.
  bool SetFigure(const Figure& figure);
  bool HasFigure() const { return !figure_.vertices.empty(); }

  // For a screen of this many pixels, of which only `part` is wanted. Before anything uses Colour for a frame.
  void Resize(Vec2 screen, const Rect& part);
  // Draws it, in a pass of its own and outside any other.
  void Draw(rhi::CommandList& cl, const Standing::State& state);
  // The picture, with its colours multiplied by their opacity.
  rhi::TextureHandle Colour() const { return colour_; }
  u32 Width() const { return width_; }
  u32 Height() const { return height_; }

private:
  struct Texture {
    rhi::TextureHandle handle;
    bool needsMipmaps = false;
  };
  void Release();

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle solid_, over_;  // what hides things behind it, and what doesn't
  rhi::SamplerHandle sampler_;
  rhi::TextureHandle white_, colour_, depth_;
  rhi::BufferHandle vertices_, indices_;
  Figure figure_;
  std::vector<Texture> textures_;  // one for each part
  std::vector<CourseVertex> posed_;
  bool indicesSent_ = false;
  Vec2 screen_{1, 1};
  Rect part_{0, 0, 1, 1};
  u32 width_ = 0, height_ = 0;
};

}  // namespace ssx::online
