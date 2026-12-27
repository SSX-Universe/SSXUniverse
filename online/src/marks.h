#pragma once

#include "figure_meshes.h"

#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/style.h"
#include "ssx/rhi/device.h"

#include <span>
#include <vector>

namespace ssx::online {

// Riders' shadows, laid over the finished ground. They fall straight down, as the sky's light is everywhere, and are plain
// texture lookups by a pixel's place on the course, which a CPU rasteriser can do as well.
class Marks {
public:
  struct Shape {
    u32 firstIndex, count;
    float strength;  // of its shadow, 0 to 1
  };
  // A rider's shape: some of the triangles of their figure.
  struct Shadow {
    Vec3 low, high;  // the box around it
    std::vector<Shape> triangles;  // a later one is over the ones before
    u32 figure = 0;                // FigureMeshes::Placed
    bool seen = true;              // whether it can be in the picture
  };
  struct View {
    const CameraView& camera;
    float aspect;
    const float (&clipRows)[4][4];  // for a place less the camera's
    float nearPlane;
  };
  explicit Marks(rhi::Device& device) : device_(device) {}
  ~Marks();
  Marks(const Marks&) = delete;
  Marks& operator=(const Marks&) = delete;

  bool Init(rhi::Format colourFormat);
  // Before the course is drawn: the shadows' shapes as seen from above, in a pass of their own. Adds the four corners each
  // needs on the picture to the buffers, so before they are uploaded.
  void Begin(std::vector<Shadow> shadows, const View& view, std::vector<CourseVertex>& vertices, std::vector<u32>& indices);
  bool Any() const { return !shadows_.empty(); }
  void DrawShapes(rhi::CommandList& cl, const FigureMeshes& figures);
  // Inside a pass without depth, over a picture whose depth is `depth`.
  void Draw(rhi::CommandList& cl, const View& view, rhi::BufferHandle vertices, rhi::BufferHandle indices, rhi::TextureHandle depth,
            u32 width, u32 height, float shade);

private:
  Vec3 Cell(size_t index) const;  // where it is in the texture, and its side, all as parts of the texture
  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle shadowPipeline_;
  rhi::SamplerHandle depthSampler_, shadowSampler_;
  rhi::TextureHandle shapes_;
  u32 cells_ = 0;  // on each side of `shapes_`
  std::vector<Shadow> shadows_;
  u32 firstCorner_ = 0;  // the first index of the shadows' corners
};

}  // namespace ssx::online
