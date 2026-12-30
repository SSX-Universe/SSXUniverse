#pragma once

#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"
#include "ssx/rhi/device.h"

#include <span>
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
  // In place of the one before, with the pictures that Standing::State::spray uses. False if it can't be drawn, which leaves
  // none.
  bool SetFigure(const Figure& figure, std::span<const Image> pictures = {});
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
  Texture MakeTexture(const Image& image, const char* name, bool solid = false);
  void PlaceSpray(const Standing::State& state);

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle solid_, over_, light_;  // what hides things behind it, what doesn't, and what adds to it
  rhi::SamplerHandle sampler_, edges_;  // the second doesn't repeat a picture
  rhi::TextureHandle white_, colour_, depth_;
  rhi::BufferHandle vertices_, indices_;
  Figure figure_;
  std::vector<Texture> textures_, shines_;  // one for each part; what it reflects, without a handle for one that doesn't
  std::vector<CourseVertex> posed_;
  // Of what burns on them: as they are, and for light, as opaque as they are bright. Without a handle for one that isn't there.
  std::vector<Texture> pictures_, lights_;
  struct Puffs {
    u32 picture = 0;
    bool adds = false;
    u32 first = 0, count = 0;  // in `spray_`
  };
  std::vector<Puffs> puffs_;
  std::vector<CourseVertex> spray_;
  rhi::BufferHandle sprayVertices_;
  size_t sprayRoom_ = 0;
  bool indicesSent_ = false;
  Vec2 screen_{1, 1};
  Rect part_{0, 0, 1, 1};
  u32 width_ = 0, height_ = 0;
};

}  // namespace ssx::online
