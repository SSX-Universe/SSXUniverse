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

// The track somebody leaves: points along it, the last of which is where they are now.
class Track {
public:
  // `now` as it is this frame. A new stretch begins when it comes on.
  void Follow(const Pressing& now, const CourseTracks& look);
  void Clear() { points_.clear(); }
  // Adds its triangles, lying on the snow, to what is drawn with the texture.
  void Shape(const CourseTracks& look, std::vector<CourseVertex>& vertices, std::vector<u32>& indices) const;
  size_t Points() const { return points_.size(); }

private:
  struct Point {
    Vec3 left, right, up;
    float aside = 0.0f, crestLeft = 0.0f, crestRight = 0.0f;
    bool begins = false;  // nothing leads here from the point before
    u32 number = 0;
  };
  std::vector<Point> points_;
  u32 next_ = 0;
  bool on_ = false;
  bool moving_ = false;  // the last point still goes with the rider
};

// Riders' shadows and tracks, laid over the finished ground. Shadows fall straight down, as the sky's light is everywhere.
// Both are plain texture lookups by a pixel's place on the course, which a CPU rasteriser can do as well.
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
  void SetTracks(u32 firstIndex, u32 indexCount) { firstTrack_ = firstIndex, trackIndices_ = indexCount; }
  bool Any() const { return !shadows_.empty() || trackIndices_ > 0; }
  void DrawShapes(rhi::CommandList& cl, const FigureMeshes& figures);
  // Inside a pass without depth, over a picture whose depth is `depth`.
  void Draw(rhi::CommandList& cl, const View& view, rhi::BufferHandle vertices, rhi::BufferHandle indices, rhi::TextureHandle depth,
            u32 width, u32 height, rhi::TextureHandle trackTexture, float trackBrightness, float shade);

private:
  Vec3 Cell(size_t index) const;  // where it is in the texture, and its side, all as parts of the texture
  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle shadowPipeline_, trackPipeline_;
  rhi::SamplerHandle depthSampler_, shadowSampler_, trackSampler_;
  rhi::TextureHandle shapes_;
  u32 cells_ = 0;  // on each side of `shapes_`
  std::vector<Shadow> shadows_;
  u32 firstCorner_ = 0;  // the first index of the shadows' corners
  u32 firstTrack_ = 0, trackIndices_ = 0;
};

}  // namespace ssx::online
